# DualLink
Remote Play local de Nintendo Switch a New Nintendo 3DS / XL, sin servidor de PC.
Proyecto iniciado y probado en hardware por **[SrJxrx](https://github.com/SrJxrx)**.
Actualmente experimental: cliente 0.4.2 (3DSX) / 0.4.3 (CIA con actualizador).

## Instalación
- Switch: instalar el módulo de captura adaptado de Frame Tap 0.7.22, siguiendo [estas instrucciones](frametap/INSTALL.md). No requiere actualizar el firmware; respaldar el módulo original antes de reemplazarlo.
- New 3DS: abre FBI → Remote Install → Scan QR Code y escanea el [QR de instalación](updates/install-qr.png) (se genera con la primera publicación correcta). También puedes [descargar el CIA más reciente](updates/DualLink.cia) para instalarlo manualmente. Abre DualLink desde HOME. El 3DSX se ofrece aparte.

### Instalar mediante QR
![QR de instalación de DualLink para FBI](updates/install-qr.png)

El QR siempre apunta al último CIA publicado correctamente. La instalación inicial necesita acceso a Internet; el juego remoto continúa funcionando por LAN.
- Misma LAN privada; activar transmisión y controles en Frame Tap; en DualLink elegir Y y escribir la IP.
- El actualizador del CIA comprueba la versión publicada una vez al día, o con SELECT. Descarga por HTTPS con verificación de certificados, verifica tamaño, SHA-256 y el ID del título antes de instalar; solicita confirmación. Si aún no existe manifest publicado, el cliente sigue funcionando. No se recomienda exponer los puertos del servidor a Internet.

## Estado
- En hardware se confirmó captura del HOME, vídeo H.264 Main 512×288 y controles; las franjas de display se corrigieron con doble búfer.
- 0.4.2 añade cola acotada, MVD en hilo separado, zoom, L3/R3, HOME y captura táctiles. La latencia con ese nuevo método, el CIA nativo y el actualizador aún requieren pruebas físicas.
- El audio se recibe pero todavía no se reproduce. La latencia/nitidez no están a la altura de una solución terminada.

## Créditos
- **SrJxrx** — idea, dirección del proyecto, pruebas y desarrollo colaborativo.
- [Tomás Uribe / TomasUribe — Switch Frame Tap](https://github.com/TomasUribe/switch-frame-tap) — servidor de captura base, protocolo SFTR/SFTI, captura HOME y mando virtual. El parche `frametap/` modifica su código GPL-2.0-only; conserva la licencia aplicable y su commit de origen.
- [AuroraStudios84 — 3DSRP](https://github.com/aurorastudios84/3dsrp) — referencia técnica de uso de MVD, separación decodificación/render y empaquetado de CIA.
- [exelix11 — SysDVR](https://github.com/exelix11/SysDVR), [Moonlight-N3DS](https://github.com/zoeyjodon/moonlight-N3DS) — referencias para las pruebas iniciales de streaming.
- [devkitPro / libctru](https://github.com/devkitPro/libctru), [libnx](https://github.com/switchbrew/libnx), [Atmosphère](https://github.com/Atmosphere-NX/Atmosphere), [curl](https://curl.se/) y [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) — toolchains y bibliotecas.
- [3DSGuy / Project_CTR](https://github.com/3DSGuy/Project_CTR) y [carstene1ns / 3ds-bannertool](https://github.com/carstene1ns/3ds-bannertool), originalmente de Steveice10 — empaquetado de CIA.
- Este es un proyecto comunitario no oficial; no está afiliado a Nintendo, Sony ni los proyectos anteriores. Los gráficos de DualLink son originales. Las referencias no implican que sus autores participen del proyecto.
- Las licencias de las dependencias y del parche se respetan; la visibilidad pública no cambia las condiciones de licencia de componentes externos.

## Compilar
`make test`, `make 3ds`, `make switch`. Los workflows compilan los artifacts nativos. El workflow CIA utiliza una versión inmutable por cada incremento de `3ds/version.h`. Los binarios de actualización se publican únicamente si el repositorio es público y el build de main supera las comprobaciones. El histórico del prototipo se conserva en [docs/prototype-history.md](docs/prototype-history.md).
