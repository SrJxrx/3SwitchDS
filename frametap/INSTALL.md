# 3SwitchDS Host - adaptación de Switch Frame Tap para New 3DS

Proyecto derivado de Switch Frame Tap v0.7.22, TomasUribe, GPL-2.0-only.
Código upstream: https://github.com/TomasUribe/switch-frame-tap/tree/1876149aa8ec4dec2977d454159735a8cfa66a49

Esta compilación modifica solamente el sysmodule de captura existente. Conserva
el launcher de memoria, configuración, overlay, entrada virtual y protocolo SFTR.
En red utiliza 512x288, H.264 Main nivel 3.0, objetivo máximo 30 fps, objetivo
de bitrate adaptable ~2 Mbps (no es un límite garantizado). El modo USB no cambia.
El perfil de captura anterior fue probado por SrJxrx en Switch 22.5.0 / Atmosphère 1.12.2 y New 3DS XL, incluyendo HOME y juegos. Esta revisión añade un watchdog de mando de 200 ms; aún necesita pruebas físicas. No reduce todavía la reserva de memoria original. El código se compila con la referencia de Atmosphère 1.11.2 del upstream, no requiere instalarla en tu consola.

## Antes de instalar

1. Comprueba que Switch Frame Tap original v0.7.22 ya funciona. Apaga su streaming.
2. Desactiva el inicio automático de Switch Frame Tap desde Sysmodules y reinicia
   en tu EmuMMC, para que el proceso no esté ejecutándose al cambiar el archivo.
3. Copia el archivo original
   `/atmosphere/contents/0100000000000C20/exefs.nsp`
   a una carpeta de respaldo FUERA de atmosphere/contents, por ejemplo
   `/duallink-backup/FrameTap-0.7.22/exefs.nsp`. Verifica que la copia existe.
4. Del ZIP experimental, copia solo el nuevo exefs.nsp a la misma ruta.
   No borres otras carpetas ni cambies versión de firmware o Atmosphère.
   No copies ni modifiques 0100000000000C21: es el launcher original.
5. Reactiva el inicio automático de Frame Tap, reinicia y espera ~30 segundos.
   No uses la opción de actualizar Frame Tap desde su manager durante esta prueba.

## Prueba

Configura Frame Tap original (LAN, controles desde el visor, HOME y overlays).
Primero intenta verlo con el visor Android, antes de usar la Nintendo 3DS. El
visor debe indicar 512x288. Después abre 3SwitchDS en HOME, usa Y para guardar la IP, X para una prueba sin MVD y A para conectar con vídeo, audio y controles. Si Android no muestra vídeo o el probe no recibe paquetes, no pruebes A; comparte el resultado.

## Volver al original

Desactiva el inicio automático de Frame Tap y reinicia. Restaura el archivo
original exefs.nsp desde el respaldo y reactiva el inicio automático. Reinicia.
Si la consola no inicia, arranca Hekate y usa su modo USB SD o acceso externo
a la SD para restaurar el respaldo. No hay cambios al firmware ni al launcher.

## Código fuente

El parche completo, generador de parámetros y manifiesto están en source/.
Clona el commit de Frame Tap indicado arriba, ejecuta
`python3 adapt.py RUTA_AL_REPO`, clona Atmosphere 1.11.2 recursivamente en
ref/Atmosphere y usa tier4/applet-mitm/build.sh. El workflow del repositorio automatiza las mismas etapas. El paquete solo contiene el sysmodule de reemplazo: debes conservar el manager, memory helper y overlay de Frame Tap 0.7.22. Las licencias upstream siguen vigentes.

