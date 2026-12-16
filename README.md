# 3SwitchDS

**Remote Play de Nintendo Switch a New Nintendo 3DS / New 3DS XL, sin PC.**

[Descargas y versiones](https://github.com/SrJxrx/3SwitchDS/releases) · [Instalar en Switch](frametap/INSTALL.md) · [Instalar en New 3DS](#instalar-en-new-3ds-mediante-qr)

Proyecto comunitario de **[SrJxrx](https://github.com/SrJxrx)**. Permite jugar y navegar por HOME a través de una LAN privada con vídeo H.264, sonido y mando virtual.

## Descargas

| Plataforma | Archivo |
|---|---|
| Nintendo Switch | `3SwitchDS-Switch.zip` (host independiente, beta) |
| New Nintendo 3DS | `3SwitchDS-New3DS.cia` o [QR directo para FBI](#instalar-en-new-3ds-mediante-qr) |
| Recuperación | `3SwitchDS-Recovery.cia` |
| Código fuente del host | `3SwitchDS-Host-source.zip` |

Los archivos se publican en [Releases](https://github.com/SrJxrx/3SwitchDS/releases) tras compilar correctamente. El cliente también se actualiza desde su menú con SELECT.

## Compatibilidad y estado
- 0.5.5: placa ovalada con márgenes mayores y letras separadas en el banner HOME, sin cambios en streaming, audio, ni controles. Los límites del modelo y la posición del texto pasan pruebas geométricas; falta validación en HOME. En la prueba del cliente anterior, el drift virtual desapareció; los microcortes de audio siguen pendientes de comprobación.
- 0.5.4: nuevo repositorio oficial y actualizador migrado, sin cambiar el Title ID ni las preferencias guardadas. Conserva el banner 3D de 0.5.3. La beta del host corrige el error de compilación del gestor.
- Perfil de servidor anterior confirmado en Switch **22.5.0 / Atmosphère 1.12.2** con EmuMMC y New 3DS XL: HOME, juegos, vídeo 512×288 Main L3.0 y controles. El CIA 0.4.3 inicia desde HOME.
- 0.5.3: banner 3D rediseñado con modelos al 57% de su tamaño previo, composición centrada, nombre y subtítulo de alto contraste. Confirmado en hardware: el banner mejoró, aunque aparecieron recortes en los bordes del panel; 0.5.5 intenta resolverlos.
- 0.5.2: el banner 3D original pasa al canal normal de actualizaciones; también se publica un CIA de recuperación con banner plano y el mismo Title ID. El modelo aún requiere validación física en HOME.
- 0.5.1: IP guardada y verificada con API de SD directa, conexión A sin teclado si existe IP guardada, audio con precarga adaptativa de 40–60 ms y diagnóstico de cortes; requiere pruebas físicas.
- 0.5.0: nueva identidad, interfaz original, dirección IP persistente, controles táctiles, receptor de red separado, zonas muertas reajustadas, escalado por filas y audio PCM estéreo a 48 kHz mediante NDSP. La captura, UI y audio de 0.5.0 fueron confirmados en una New 3DS XL, con 29 FPS en una medición. Las mejoras de 0.5.1 necesitan nuevas pruebas. No se garantiza una mejora concreta de FPS/latencia.
- Solo New 3DS; no se admite Old 3DS. El perfil de resolución y bitrate del host no cambian para esta prueba.
- Este es el repositorio oficial desde 0.5.4. [DualLink](https://github.com/SrJxrx/DualLink) permanece como canal de migración de las versiones antiguas. No desinstales la aplicación: el Title ID sigue siendo el mismo.

## Instalación en Switch

**3SwitchDS Host 0.1.0-beta** es una adaptación independiente basada en **Switch Frame Tap v0.7.26**, GPL-2.0-only. Tiene su propio programa de Homebrew, servicio, IDs de sysmodules y configuración. El host anterior de 0.7.22 fue probado en hardware; el nuevo host necesita pruebas físicas.

1. Si ya usas Frame Tap original o el reemplazo anterior, desactiva su inicio automático y reinicia. Pueden estar instalados ambos, pero no activos juntos.
2. Descarga `3SwitchDS-Switch.zip` de [Releases](https://github.com/SrJxrx/3SwitchDS/releases).
3. Extrae las carpetas `atmosphere` y `switch` en la raíz de la SD, sin borrar otros archivos. Reinicia en EmuMMC.
4. Abre **3SwitchDS Host** en Homebrew Menu. Comprueba la IP y el estado; A activa/desactiva el streaming y Y configura el inicio automático.
5. Conecta desde la New 3DS usando la IP que muestra el host.

La configuración por defecto es LAN, HOME, controles y audio. No necesita instalar Switch Frame Tap por separado ni sustituir sus archivos. El launcher verifica memoria libre y evita iniciar si detecta el host original. No actualices firmware. Consulta [instalación y recuperación](frametap/INSTALL.md). Solo en LAN privada de confianza; no expongas el puerto a Internet.

## Instalar en New 3DS mediante QR
![QR permanente para FBI](updates/install-qr.png)

Abre FBI → Remote Install → Scan QR Code. También puedes [descargar el CIA](updates/3SwitchDS.cia). El QR apunta a la última compilación publicada correctamente. En clientes antiguos pulsa SELECT para buscarla; el mismo Title ID conserva la instalación.
- A: conectar con el último host sin teclado; Y: cambiar la IP guardada; X: prueba de paquetes sin MVD. START: salir. SELECT: buscar actualizaciones.
- Durante la transmisión: L3, R3, HOME y captura en la pantalla táctil; mute, filtro, zoom y stop. Mantén START+SELECT para desconectar.
- Toca el estado para ver estadísticas y el valor de los sticks. El audio requiere DSP funcional (si NDSP no inicia, verifica que la consola tiene el firmware DSP extraído/configurado mediante las herramientas habituales de Luma).
- Desde 0.5.2, el actualizador normal instala el modelo 3D original convertido con [pycgfx](https://github.com/skyfloogle/pycgfx) (MIT). El banner de 0.5.2 fue confirmado en hardware; la composición de 0.5.3 mejoró, pero se detectaron recortes en la placa; el diseño ovalado de 0.5.5 queda pendiente de validación física. Si HOME falla al seleccionar el título, reinicia y reinstala el [CIA de recuperación plano](updates/3SwitchDS-flat.cia) con [su QR para FBI](updates/install-flat-qr.png), sin seleccionar 3SwitchDS. Conserva la última versión plana anterior en [0.5.1](updates/DualLink-501.cia).
- El actualizador comprueba HTTPS, tamaño, SHA-256 y título antes de instalar y pide confirmación; si falla la instalación directa guarda un CIA verificado para FBI.

## Créditos
- **SrJxrx** — idea, dirección del proyecto, pruebas y desarrollo colaborativo.
- [Tomás Uribe / TomasUribe — Switch Frame Tap](https://github.com/TomasUribe/switch-frame-tap) — servidor de captura base, protocolo SFTR/SFTI, captura HOME y mando virtual. El host independiente `frametap/` deriva de v0.7.26 bajo GPL-2.0-only y conserva los avisos de licencia y su commit exacto.
- [AuroraStudios84 — 3DSRP](https://github.com/aurorastudios84/3dsrp) — referencia técnica de uso de MVD, separación decodificación/render y empaquetado de CIA.
- [exelix11 — SysDVR](https://github.com/exelix11/SysDVR), [Moonlight-N3DS](https://github.com/zoeyjodon/moonlight-N3DS) — referencias para las pruebas iniciales de streaming.
- [devkitPro / libctru](https://github.com/devkitPro/libctru), [libnx](https://github.com/switchbrew/libnx), [Atmosphère](https://github.com/Atmosphere-NX/Atmosphere), [curl](https://curl.se/) y [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) — toolchains y bibliotecas.
- [3DSGuy / Project_CTR](https://github.com/3DSGuy/Project_CTR) y [carstene1ns / 3ds-bannertool](https://github.com/carstene1ns/3ds-bannertool), originalmente de Steveice10 — empaquetado de CIA.
- Este es un proyecto comunitario no oficial; no está afiliado a Nintendo, Sony ni los proyectos anteriores. Los gráficos de 3SwitchDS son originales. Las referencias no implican que sus autores participen del proyecto.
- Las licencias de las dependencias y del parche se respetan; la visibilidad pública no cambia las condiciones de licencia de componentes externos.

## Compilar
`make test`, `make 3ds`, `make switch`. Los workflows compilan los artifacts nativos. El workflow CIA utiliza una versión inmutable por cada incremento de `3ds/version.h`; incrementa la versión también para distribuir cambios del host. La Release combina el CIA verificado con el ZIP del host compilado y sus correspondientes fuentes. Los binarios de actualización se publican únicamente si el repositorio es público y el build de main supera las comprobaciones. El histórico del prototipo se conserva en [docs/prototype-history.md](docs/prototype-history.md).


## Host v0.1.1 (release 0.5.6)

Nueva interfaz gráfica táctil, corrección de transición HOME/juegos y opción **L / Updates**. Para instalar una actualización del host, desactiva su inicio automático y reinicia; después comprueba e instala desde el manager. No requiere volver a descargar el ZIP manualmente una vez instalado este host. Consulta [instrucciones](frametap/INSTALL.md). Verificación en consola pendiente.

## Host v0.1.2 (release 0.5.7)

Al pulsar HOME desde New 3DS, el host solicita una nueva sesión de captura y prueba primero el compositor del menú, sin cerrar deliberadamente la conexión. El cliente marca vídeo atrasado. Corrección experimental pendiente de prueba en hardware, no resuelve todavía el crash al reconectar. Actualiza ambos componentes.
