<div align="center">

<img src="docs/assets/icon.png" alt="LoaderThemes Logo" width="140" />

# LoaderThemes

[![Website](https://img.shields.io/badge/Website-fakerdoeslinux.github.io%2Floaderthemes-3b82f6?style=for-the-badge)](https://fakerdoeslinux.github.io/loaderthemes/)
[![Release](https://img.shields.io/badge/Release-v1.0.0-10b981?style=for-the-badge)](https://github.com/fakerdoeslinux/loaderthemes/releases/tag/v1.0.0)

<br />

<img src="docs/assets/credits-banner.svg" alt="Google DeepMind | OpenBot" width="460" />

</div>

---

## Features
- **Google Material Dark & Sharp Edges**: `#202124` / `#292A2D` elevated surfaces, `#4285F4` Google Blue accents, crisp `0px` architectural corners, and the `Inter` font family.
- **Apple TV / Switch-Style Showcase**: Top segmented tab bar, widescreen hero preview with one-tap install/activate actions, and a 4-card horizontal shelf browser.
- **One-Tap Install & Activate**: Copies `.them` files and image folders directly to `sd:/apps/usbloader_gx/theme/` with a live progress bar.
- **Automatic `GXGlobal.cfg` Activation**: Updates `theme = sd:/apps/usbloader_gx/theme/<file>.them` cleanly while preserving all other USB Loader GX settings.
- **76 Curated Themes Bundled Offline**: Ready to preview and install right out of the box, plus an **Installed** tab to manage local SD themes.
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
- **Bug Fixes & Audit**: OpenBot
- **FAKERH0G**: Creator & SD Theme Curator
- **Avery / The Smash Hawk**: Custom USB Loader GX Theme Collection

### Theme Sources (bundled)
- [Avery's Custom USB Loader GX Themes (Google Drive)](https://drive.google.com/drive/u/0/folders/1Cwah2CnN6Y3Xb7euatvVsrVNBQHEs8Z2)
- [Nintendo sWiich Dark & Light by yuuiko (Archive.org)](https://archive.org/details/nintendo-s-wiich)
- [Dark City GX 4.0 (Archive.org)](https://archive.org/details/darkcity_202506)
- [GBAtemp: Other Files (Wii/Wii U) / USB Loader GX themes](https://gbatemp.net/download/categories/other-files.166/)
- [nully (GBAtemp resources)](https://gbatemp.net/members/nully.722380/#resources) — Default+, minUI, Wii Menu GX/Tabs, Proto v2, Zinc UX, RetroTV, Animal Crossing, Material OS, Super Switch, Wii Gogh, Reddish tutorial sample.
- [jwmu: Accurate Wii Menu USBLoader GX Theme](https://gbatemp.net/download/accurate-wii-menu-usbloader-gx-theme.38994/)
- [chrisj91: Default Dark v2](https://gbatemp.net/download/wii-usb-loader-gx-theme-v2-default-dark.39412/)
- [softmodderpr / BlizzardPR: Frutiger Aero](https://gbatemp.net/download/frutiger-aero.40099/)
- [IanMoe: VanillaX](https://gbatemp.net/download/usb-loader-gx-theme-vanillax.39151/) (base credit: Leo Bernal)
- [Kirbeast: Dark Wii USB Loader GX Themes](https://gbatemp.net/threads/dark-wii-usb-loader-gx-themes.584493/) ([Archive.org mirror](https://archive.org/details/dark-usb-loader-gx-themes))
- [RiiConnect24 / liam2503 / Larsenv: USB Loader GX themes](https://archive.org/details/usb-loader-gx-riiconnect-24-themes)
- [DanMixer (Nintendo Soft): Coleção de Temas USB Loader GX](https://nintendomos.blogspot.com/2019/04/colecao-temas-para-usb-loader-gx.html)
- [bandithedoge: Arc](https://gbatemp.net/download/usb-loader-gx-theme-arc.35867/)
- [Codemastershock: Inverted](https://gbatemp.net/download/inverted-theme-for-usb-loader-gx.36328/)
- [Griffballchamp: Kentucky Wildcats](https://gbatemp.net/download/usb-loader-gx-theme-kentucky-wildcats.36062/)
- [USB Loader GX official repo/assets](https://github.com/wiidev/usbloadergx) (v4 theme reference)

*Compatibility note:* themes marked v2 (Proto, Default Dark v2) target USB Loader GX v4.0 r1282+; some themes use large assets and may need newer loader versions.

## Building from Source
Requires `devkitPPC`, `wut`, `wut-tools` (`wuhbtool`, `elf2rpl`), `wiiu-sdl2`, `wiiu-sdl2_ttf`, `wiiu-sdl2_image`, and `wiiu-sdl2_gfx`:

```bash
make -j$(nproc)
```

Copy `LoaderThemes.wuhb` to `sd:/wiiu/apps/LoaderThemes.wuhb`.
