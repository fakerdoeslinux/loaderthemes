<div align="center">

<img src="docs/assets/icon.png" alt="Themeir Logo" width="140" />

# Themeir

[![Website](https://img.shields.io/badge/Website-fakerdoeslinux.github.io%2Fthemeir-3b82f6?style=for-the-badge)](https://fakerdoeslinux.github.io/themeir/)
[![Release](https://img.shields.io/badge/Release-v1.0.0-10b981?style=for-the-badge)](https://github.com/fakerdoeslinux/themeir/releases/tag/v1.0.0)

<br />

<div style="display:flex;align-items:center;justify-content:center;gap:18px;flex-wrap:wrap;">
  <img src="docs/assets/google-deepmind-wordmark.svg" alt="Google DeepMind" height="24" />
  <img src="docs/assets/openbot-logo-lilac-dark.svg" alt="OpenBot" height="26" />
</div>

</div>

---

## Features
- **Black-Gradient Glass Interface**: Inspired by Themiify, UTheme, Apple, and Google design with native Wii U `SDL2`, `SDL2_ttf`, `SDL2_image`, `SDL2_gfx`, and the `Inter` font family.
- **Visual Card Grid Browser**: 3×2 thumbnail grid with left vertical navigation sidebar and full-size preview & install modal.
- **One-Tap Install & Activate**: Copies `.them` files and image folders directly to `sd:/apps/usbloader_gx/theme/` with a live progress bar.
- **Automatic `GXGlobal.cfg` Activation**: Updates `theme = sd:/apps/usbloader_gx/theme/<file>.them` cleanly while preserving all other USB Loader GX settings.
- **17 Curated Themes Bundled Offline**: Ready to preview and install right out of the box, plus an **Installed** tab to manage local SD themes.
- **GamePad Touch & Controller Support**: Full support for Wii U GamePad touchscreen, D-Pad, Left Stick, L/R, and Pro Controller.

## Controls
| Input | Action |
|---|---|
| **D-Pad / Touch** | Navigate themes |
| **L / R** | Switch tabs (`Theme Store`, `Installed`, `Credits`) |
| **A** | Preview / Install & Activate |
| **B** | Close modal / Back |
| **X** | Activate Only / Refresh SD List |
| **Y** | View Credits |
| **+ / Start** | Exit to Wii U Menu |

## Credits & Sources
- **App Built by**: Google DeepMind
- **OpenBot**: Audited and fixed Wii U input, rendering, SD-card, and crash-safety issues
- **FAKERH0G**: Creator & SD Theme Curator
- **Avery / The Smash Hawk**: Custom USB Loader GX Theme Collection

### Web Theme Sources
- [Avery's Custom USB Loader GX Themes (Google Drive)](https://drive.google.com/drive/u/0/folders/1Cwah2CnN6Y3Xb7euatvVsrVNBQHEs8Z2)
- [Nintendo sWiich Dark & Light by yuuiko (Archive.org)](https://archive.org/details/nintendo-s-wiich)
- [Dark City GX 4.0 (Archive.org)](https://archive.org/details/darkcity_202506)

## Building from Source
Requires `devkitPPC`, `wut`, `wut-tools` (`wuhbtool`, `elf2rpl`), `wiiu-sdl2`, `wiiu-sdl2_ttf`, `wiiu-sdl2_image`, and `wiiu-sdl2_gfx`:

```bash
make -j$(nproc)
```

Copy `Themeir.wuhb` to `sd:/wiiu/apps/Themeir.wuhb`.
