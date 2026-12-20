# OptiCraft Heritage DS — port nativo para Nintendo 3DS (Old 3DS)

Este documento resume el plan, la arquitectura, los cambios y la validación del
port nativo para Nintendo 3DS de la versión DS/DSi de Danielpro9
(`OptiCraft-Heritage-DS-DSi-Port`). El motor de juego, el renderer de captura DSi
y toda la lógica del juego siguen siendo los del port DS/DSi; sólo se ha
sustituido la capa de hardware DS por una capa 3DS (`src/ctr/`) sobre libctru y
citro3d (PICA200).

## Plan multifase ejecutado

| Fase | Contenido | Estado |
|---|---|---|
| 0. Toolchain y emulación | devkitARM/devkitPro 3DS en `/opt/devkitpro`, Azahar 2127.1.1 extraído, Xvfb `:99` aislado (OpenGL por software) | Completada |
| 1. Capa de plataforma 3DS | `src/ctr/`: init libctru/fs/gfx/APT, mapeo HID y táctil, reloj monotónico, almacenamiento `sdmc:/OptiCraftDSi`, stubs de red/crash/sonido | Completada |
| 2. Render PICA200 | Núcleo de `src/ctr/render/` (copiado del port 3DS 105.0 como apoyo), shim GL fixed-point de libnds, pantalla superior 400x240 (mundo 5:3 con píxel cuadrado y GUI a panel completo), pantalla inferior 320x240 desde el canvas 2D DSi | Completada |
| 3. Texturas a calidad original | Ruta RGBA8 directa al PICA200 sin cuantización DS (paleta/ARGB1555), sin reducción de resolución y sin compresión; se saltan los atajos DSi de VRAM insuficiente | Completada |
| 4. Entrada, guardado y flujo de juego | D-pad/Circle Pad, A/B/X/Y/L/R/START/SELECT, táctil en pantalla inferior (hotbar, mapa, botones, teclado virtual, inventario), guardado en SD y salida limpia | Completada |
| 5. Audio | Backend NDSP (`SoundManager_3DS.cpp` + `DsStreamFile` + decodificador ADPCM, tomados del port 3DS como apoyo) que reproduce los `.adp` cortos y los `.pcm` en streaming del `assets.pak` | Completada (requiere `dspfirm.cdc`) |
| 6. Empaquetado y validación | `.3dsx` + `.smdh`, `.cia` con makerom v0.18.3, árbol SD listo en `dist/3ds/sd/`, pruebas headless de arranque/menús/mundo/inventario/pausa/guardado/audio | Completada |

## Arquitectura

- **Código de juego**: sin cambios en la lógica; se compila con
  `DSI_PLATFORM=1`, `DSI_3DS_BUILD=1`, `CTR_PLATFORM=1`, `NO_NETWORK`.
- **Capa hardware (`src/ctr/`)**:
  - `ctr_system3ds.cpp`: libctru (gfx, fs, hid, apt, tiempo). Mapea Circle Pad
    a D-pad además del D-pad físico; el táctil de 320x240 se convierte al espacio
    lógico 256x192 del canvas DSi.
  - `ctr_gl_shim.cpp`: implementación de la API GL fixed-point de libnds sobre
    citro3d; recoge vértices, traduce matrices, estado de niebla/blend/cull y
    texturas, y presenta la pantalla inferior como textura 320x240.
  - `ctr_platform.cpp`: compatibilidad libnds (vídeo 2D falso, VRAM H+I para el
    canvas táctil, bootstrap, almacenamiento, rasterizado del canvas inferior a
    RGBA 320x240).
  - `render/` (`DsRender`, `DsMatrix`, `DsTexture`, shader `DsShader.v.pica`):
    núcleo PICA200 copiado/adaptado del port 3DS de OptiCraft Heritage 105.0
    como apoyo.
  - `audio/`: `DsStreamFile` y decodificador ADPCM del port 3DS como apoyo.
- **Pantalla superior (400x240)**:
  - Mundo 3D: proyección 4:3 original escalada en X por `(256/192)/(400/240)=0.8`
    para obtener aspecto 5:3 con píxeles cuadrados (FOV horizontal más ancho,
    sin estirar la imagen).
  - GUI/HUD/menús 2D: ortográfica al panel completo 400x240 (sin bandas negras).
  - Texturas RGBA8 sin compresión mediante `ctrGlUploadTextureRgba()`.
- **Pantalla inferior (320x240)**: se sigue usando el canvas software 8bpp
  256x192 del port DSi (mapa, hotbar, botones, inventario, teclado virtual) y se
  sube como textura 320x240 con escala 5/4.
- **Texturas**: `RenderEngine` mantiene resolución y RGBA8 originales en 3DS
  (no se aplica el `halve` ni el median-cut de DSi). `RenderAPI_DSI` conserva
  una copia RGBA8 (`DsiTexture::sourceRgba`) y la sube directamente al PICA200;
  las teselas del atlas de terreno también se generan RGBA8 desde esa fuente.
  Las copias DS de 15 bits se mantienen sólo para los consumidores 2D de la
  pantalla inferior.
- **Audio**: `SoundManager_3DS.cpp` (NDSP, 24 canales SFX + 1 de streaming,
  caché LRU de SFX decodificados, anillo de 6 buffers PCM16 con hilo de recarga).
  Lee `resources/sound|newsound/*.adp`, `resources/streaming/*.pcm` y
  `resources/music/*.pcm` del `assets.pak`. Sin `dspfirm.cdc` el juego arranca
  igualmente en silencio y lo registra en `debug.log`.
- **Red**: deshabilitada en esta build (`NO_NETWORK`, stubs en `ctr_nonet.cpp`).

## Assets usados

`assets.pak` de `/home/user/OptiCraftHeritage-105.0/bin/ps2/usb/MCBETA/assets.pak`
(812 entradas, 213.628.864 bytes; copia idéntica en `dist/3ds/assets.pak` y
`dist/3ds/sd/OptiCraftDSi/assets.pak`). No se modificó el pak: contiene los PNG
originales (sin compresión con pérdida; el PNG es sin pérdida) y los recursos de
audio `.adp`/`.pcm` que el backend NDSP reproduce. Las texturas se suben a
PICA200 como RGBA8 sin comprimir y a resolución original (p. ej. `terrain.png`
256x256 con teselas 16x16, `gui/items.png` 256x256, pieles y GUI a tamaño real).

## Compilar

```bash
export PATH=/opt/devkitpro/devkitARM/bin:/opt/devkitpro/tools/bin:$PATH
cd /home/user/OptiCraft-DS-3DS
make -f Makefile.3ds -j4        # dist/3ds/OptiCraft.3dsx + .smdh
make -f Makefile.3ds cia        # dist/3ds/OptiCraft.cia (makerom en .tools/makerom)
```

- `makerom` v0.18.3 está en `.tools/makerom/makerom`.
- El manifiesto CIA es `resources/3ds_cia.rsf`: hereda la postura de lanzamiento
  probada en Old 2DS del port 3DS (modo Legacy 64 MB / 268 MHz, SystemCallAccess
  completo, mapeos VRAM y DSP, logo Homebrew, banner y versión) con identidad
  propia (`UniqueId 0x0F71D`, `ProductCode CTR-P-OPTD`, título "OptiCraft
  Heritage DS") para convivir con el CIA del port 3DS 105.0 (`0x0F71C`).

## Instalar en la consola

El árbol listo para copiar a la raíz de la SD está en `dist/3ds/sd/`:

```
sd/
  3ds/OptiCraft.3dsx        -> Homebrew Launcher
  OptiCraft.cia             -> instalar con FBI (o similar)
  OptiCraftDSi/assets.pak   -> sdmc:/OptiCraftDSi/assets.pak
```

- Para audio en hardware real se necesita `sdmc:/3ds/dspfirm.cdc` (volcado del
  firmware DSP de la propia consola; sin él el juego funciona en silencio).
- El juego crea/usa `sdmc:/OptiCraftDSi/` para `assets.pak`, `debug.log`, ajustes
  y partidas (`saves/`). El `.cia` declara `DirectSdmc` y los mapeos VRAM/DSP.
- También se puede usar el `.3dsx` con el `assets.pak` en esa misma ruta.

## Controles

- **D-pad / Circle Pad**: mover / navegar menús; en el mapa táctil, mover.
- **A**: saltar / seleccionar; **B**: atrás/cerrar; **X**: inventario;
  **Y**: agacharse; **START**: pausa/menú (Escape); **SELECT**: F3 (debug).
- **L**: colocar / acción de contenedor; **R**: romper / soltar.
- **Táctil (pantalla inferior)**:
  - Hotbar superior: seleccionar ranura.
  - Mapa: arrastrar para mirar; tocar para usar; mantener para romper.
  - Botones: pausa, 3ª persona, F3, salto, crafting, inventario (cofre),
    agacharse, lanzar; teclado virtual en campos de texto.
- **B + Izquierda/Derecha**: cambiar de ranura; **B + Arriba**: chat;
  **B + Abajo**: cambiar vista (F5).

## Validación realizada

Emulador: Azahar 2127.1.1 (AppImage extraído), Linux, Xvfb `:99` con
`LIBGL_ALWAYS_SOFTWARE=1`, sin usar el escritorio Wayland principal. SD virtual
en `$RUN/data/azahar-emu/sdmc/OptiCraftDSi/` con el `assets.pak` indicado y un
`dspfirm.cdc` de marcador para la HLE de Azahar.

Comprobado:

1. Arranque, carga de `assets.pak` (812 entradas) y logo/título sin errores.
2. Título con panorama, logo, splash y prompt; navegación A/B/D-pad.
3. Creación de mundo (teclado virtual táctil, nombre y botón Create New World).
4. Mundo renderizado con texturas nativas (terreno, hojas, agua, cielo, mano,
   entidades como ovejas), HUD superior (corazones, hambre, hotbar) y pantalla
   inferior (mapa, hotbar, botones).
5. Movimiento (D-pad), romper/colocar bloque (R/L), selección de ranura táctil.
6. Inventario (botón táctil del cofre / X): panel de inventario y crafteo en la
   pantalla inferior; cierre con B/START.
7. Pausa (START) y Opciones; retorno al juego y navegación de submenús.
8. "Save & Quit": guardado en `saves/New World1/level.dat` + `region/r.0.0.mca`
   y retorno limpio al título, con `debug.log` volcado.
9. Audio: con `dspfirm.cdc` de marcador, `ndspInit` correcto y apertura del
   stream `pak://resources/music/calm3.pcm` (22050 Hz, mono); sin `dspfirm.cdc`
   aviso en log y ejecución en silencio sin fallo.
10. Empaquetado: `.3dsx` (~4,48 MB), `.smdh` y `.cia` (~3,05 MB) generados por
    el Makefile; el `.cia` enlaza con el ELF final.

Notas: la velocidad observada en Azahar (10–20 FPS con render por software
llvmpipe) no es representativa del rendimiento en PICA200/ARM11 reales; falta
prueba en consola física Old 3DS, especialmente del `.cia` y del audio con el
`dspfirm.cdc` real. El multijugador LAN/online está deshabilitado en esta build.
