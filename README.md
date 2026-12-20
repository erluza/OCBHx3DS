# OCBHx3DS (Black Heritage)

**OCBHx3DS (Black Heritage)** is a native Nintendo 3DS port of the OptiCraft
Heritage DS/DSi codebase by Danielpro9. The original DS/DSi game and renderer
logic is kept intact while the hardware layer is replaced with a native 3DS
layer built on libctru and citro3d (PICA200), targeting Old 3DS hardware
(and New 3DS in legacy mode).

> This is a community fan project, not affiliated with or endorsed by the
> owners of any related intellectual property. No copyrighted game assets are
> included or distributed; you must supply your own `assets.pak`.

---

## Highlights

- **Native Old 3DS build**: ARM11, libctru/citro3d, `.3dsx` and installable `.cia`.
- **Dual-screen layout adapted to 3DS**: 400x240 top screen and 320x240 touch
  screen from the original 256x192 DS/DSi interface.
- **Original-quality textures**: RGBA8 uploaded directly to the PICA200 at full
  source resolution, with no palette quantization, no downscaling and no
  texture compression (terrain atlas included).
- **Expanded bottom-screen UI**: touch hotbar, map, inventory/crafting panels,
  on-screen buttons and virtual keyboard.
- **Audio**: NDSP backend with cached ADPCM sound effects and streamed music
  from `assets.pak` (`dspfirm.cdc` required on real hardware).
- **Saving**: worlds, settings and logs live in `sdmc:/OptiCraftDSi/`.
- **PC assets support**: reads the updated `assets.pak` (for example the
  OptiCraft Heritage 105.0 MCBETA `assets.pak`) directly from the SD card.

---

## Architecture

- `src/ctr/` — 3DS platform layer:
  - `ctr_system3ds.cpp`: libctru bring-up (gfx, fs, HID, APT, timing).
  - `ctr_platform.cpp`: libnds compatibility shim, storage, bottom-screen canvas
    rasterizer.
  - `ctr_gl_shim.cpp`: fixed-point DS GL API translated to citro3d/PICA200.
  - `render/`: PICA200 render core (from the OptiCraft Heritage 3DS codebase,
    used as support).
  - `audio/`: pak-aware stream reader and ADPCM decoder (support code).
- `src/platform/RenderAPI_DSI.cpp` / `RenderEngine.cpp`: original DS/DSi renderer
  with native 3DS branches for full-resolution RGBA8 textures.
- `src/platform/audio/SoundManager_3DS.cpp`: NDSP audio backend.
- `Makefile.3ds`: standalone build for devkitARM/devkitPro 3DS.
- `docs/3DS_NATIVE_PORT.md`: detailed plan, architecture, controls and test notes.

---

## Building

Requirements:

- [devkitPro](https://devkitpro.org/) with `devkitARM`, `libctru`, `citro3d`
  and `tools` (default `DEVKITPRO=/opt/devkitpro`).
- Python 3 and CMake (used by the shader-embedding step in the Makefile).

```bash
export PATH=/opt/devkitpro/devkitARM/bin:/opt/devkitpro/tools/bin:$PATH
make -f Makefile.3ds -j4        # -> dist/3ds/OptiCraft.3dsx + OptiCraft.smdh
make -f Makefile.3ds cia        # -> dist/3ds/OptiCraft.cia
```

`makerom` v0.18.3 is required for the `.cia` target. Put it on `PATH` or at
`.tools/makerom/makerom`. The CIA manifest is `resources/3ds_cia.rsf`.

---

## Installing on Nintendo 3DS

Copy the contents of the `sd/` output directory to the root of your SD card:

```text
/3ds/OptiCraft.3dsx          (Homebrew Launcher)
/OptiCraft.cia               (install with FBI or similar)
/OptiCraftDSi/assets.pak     (required game data)
```

- The CIA and the 3DSX expect `sdmc:/OptiCraftDSi/assets.pak`.
- For audio on real hardware, place `dspfirm.cdc` at `sdmc:/3ds/dspfirm.cdc`.
  Without it the game still runs, silently, and logs the reason.
- Saves, settings and `debug.log` are stored in `sdmc:/OptiCraftDSi/`.

Build the `assets.pak` from the assets you legally own; it is not included in
this repository.

---

## Controls

| Input | Action |
| --- | --- |
| D-Pad / Circle Pad | Move / navigate menus |
| A | Jump / select |
| B | Back / close |
| X | Inventory |
| Y | Sneak |
| L / R | Place / break |
| START | Pause / back |
| SELECT | Debug overlay (F3) |
| Touch screen | Hotbar, map (drag/tap/hold), on-screen buttons, virtual keyboard |
| B + Left/Right | Change hotbar slot |
| B + Up | Chat |
| B + Down | Cycle camera view |

---

## Credits

- **Danielpro9** — creator of the OptiCraft Heritage DS/DSi port.
- **OptiJuegos** — original OptiCraft Heritage clean-room engine.
- **devkitPro / libctru / citro3d / picasso** — Nintendo 3DS homebrew toolchain.
- The OptiCraft Heritage 3DS project — render core and audio backend used as
  support for the native 3DS layer.
