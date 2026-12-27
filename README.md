# Themeir

A sleek, Google & Apple-inspired **USB Loader GX** theme manager for **Wii U (Aroma)**.

![Themeir Icon](docs/assets/icon.png)

## Features
- **Black-Gradient Glass Interface**: Built with native Wii U `SDL2`, `SDL2_ttf`, `SDL2_image`, `SDL2_gfx`, and the `Inter` font family.
- **One-Tap Install & Activate**: Copies `.them` files and image folders directly to `sd:/apps/usbloader_gx/theme/` with a live progress bar.
- **Automatic `GXGlobal.cfg` Activation**: Updates `theme = sd:/apps/usbloader_gx/theme/<file>.them` cleanly while preserving all other USB Loader GX settings.
- **14 Curated Themes Bundled Offline**: Ready to preview and install right out of the box, plus an **Installed** tab to manage local SD themes.
- **GamePad Touch & Controller Support**: Full support for Wii U GamePad touchscreen, D-Pad, Left Stick, L/R, and Pro Controller.

## Controls
| Input | Action |
|---|---|
| **D-Pad / Touch** | Navigate themes |
| **L / R** | Switch tabs (`Theme Store`, `Installed`, `Credits`) |
| **A** | Install & Activate / Set Active Theme |
| **X** | Activate Only / Refresh SD List |
| **Y** | View Credits |
| **+ / Start** | Exit to Wii U Menu |

## Credits
- **App Built by**: Google DeepMind
- **FAKERH0G**: Creator & SD Theme Curator
- **Avery / The Smash Hawk** (`PNID: AVERY1234321`): Custom USB Loader GX Theme Collection

## Building from Source
Requires `devkitPPC`, `wut`, `wut-tools` (`wuhbtool`, `elf2rpl`), `wiiu-sdl2`, `wiiu-sdl2_ttf`, `wiiu-sdl2_image`, and `wiiu-sdl2_gfx`:

```bash
make -j$(nproc)
```

Copy `Themeir.wuhb` to `sd:/wiiu/apps/Themeir.wuhb`.
