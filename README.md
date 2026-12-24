**Wii U Shell Enhanced** is a community edition of the WiiU-Shell SD card file manager for Wii U.

## Install

Choose **one** of the two ZIPs below and extract it at the root of your SD card.

- [**Download for Aroma**](https://raw.githubusercontent.com/homebrewGT/WiiU-Shell/downloads-v1.1.0/WiiU-Shell-Enhanced-1.1.0-Aroma.zip) · WUHB
- [**Download for Homebrew Launcher**](https://raw.githubusercontent.com/homebrewGT/WiiU-Shell/downloads-v1.1.0/WiiU-Shell-Enhanced-1.1.0-RPX.zip) · RPX

The existing `wiiu/apps/WiiU-Shell/` install path and settings are preserved. Back up your current build and important files before updating.

## What’s new

- Faster folder browsing with progress and cancellation during long scans.
- Native GamePad keyboard for search, rename and folder creation. Press **+** to search the current folder and its subfolders.
- **X → Properties** shows folder sizes, file counts, dates and permissions. Long names and paths wrap.
- Copy and Move stay on the clipboard when you change folders. Open the destination and press **R** to paste. Transfers use a worker thread and verify copied contents before removing originals when a folder rename needs a fallback.
- A read-only viewer for TXT, CFG and Lua files, plus an **Exit** button in the **Minus** menu.

See the [user guide](https://github.com/homebrewGT/WiiU-Shell/blob/f73282288c008317e27a2c7966e6da6e9bf340d7/README.md) for controls, limitations and build instructions. A canceled transfer may leave a partial folder. Opening a ZIP extracts it into the current folder and can overwrite existing files.

## Credits and license

Thanks to **Joel16** for [NX-Shell](https://github.com/joel16/NX-Shell) and 3DShell, **rw-r-r-0644** for the Wii U port, and **Xpl0itU** for [WiiU-Shell](https://github.com/Xpl0itU/WiiU-Shell) and Aroma support. Thanks also to Preetisketch, the CyanogenMod and LineageOS contributors, StevenMattera, rock88, FlameKat53 and GaryOderNichts.

Enhanced edition by **huma_dawii** and **OpenAI Codex** (AI assistant). This is an unofficial fork distributed under the [GNU GPL v3](https://github.com/homebrewGT/WiiU-Shell/blob/f73282288c008317e27a2c7966e6da6e9bf340d7/LICENSE). [Download the corresponding source code](https://raw.githubusercontent.com/homebrewGT/WiiU-Shell/downloads-v1.1.0/WiiU-Shell-Enhanced-1.1.0-source.zip).

Both Wii U targets were cross-compiled and the Linux regression suite passed. The final 1.1.0 packages have not been tested on a physical Wii U.
