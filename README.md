# Syndicate Mod Manager

A mod manager for Assassin's Creed Syndicate on Windows. It finds the game, turns mods on or off with a switch, and keeps the original files so you can always go back.

<p align="center"><img src="docs/screenshot.png" width="800" alt="Main window: the mod list with an on/off switch for each mod, and the Play and Add mod buttons"></p>

**[Download the installer](https://github.com/DarioStar999/Syndicate-Mod-Manager/releases/latest/download/SyndicateModManager-Setup.exe)** (66 MB, two mods included)

## Install

<p align="center"><img src="docs/installer.png" width="800" alt="Installer: choice of folder, included mods and desktop shortcut"></p>

1. Run `SyndicateModManager-Setup.exe`.
2. Choose the folder and the mods you want, then press **Install**.
3. Open the program, turn your mods on and press **Apply** with the game closed.

You need 64-bit Windows 10 (2018 or later) or Windows 11. Administrator rights are not required. The program is not signed, so Windows may show an "unknown publisher" warning.

## Features

- **Finds the game by itself.** It looks for Steam, Ubisoft Connect and Epic Games installs on every drive. You can also choose the folder by hand.
- **Goes back to the original.** Turn every mod off and press **Apply**.
- **Adds mods from files.** It accepts `.zip`, `.7z`, `.rar`, `.forge` and `.data`, also dropped onto the window.
- **Handles conflicts.** When two mods change the same thing, the one higher in the list wins.
- **Leaves the game program alone.** It never changes the game's `.exe` or your saves.

## Included mods

| Mod | What it changes |
|---|---|
| DualSense Icons | PS5 buttons in every menu |
| Evie HD | 4K face and more natural hair. Applying it takes a few minutes, because it rewrites about 13 GB |

Both are optional and start turned off.

## Automatic updates

<p align="center"><img src="docs/update.png" width="800" alt="Main window with a new version ready and the Update button"></p>

When a new version is out, the program downloads it from this repository and checks it against the SHA-256 published by GitHub. Press **Update** to install it at once, or close the program and it will be installed then. Your mods and settings stay as they are.

## Uninstall

Turn every mod off, press **Apply**, then remove it from Windows Settings > Apps.

## Build

You need Visual Studio 2022 Build Tools with the C++ workload.

- `src\compila.bat` builds the program.
- `src\compila-setup.bat senza-mod` builds the program and an installer without mods, into `dist`.
- `src\compila-setup.bat` also packs the mods found in the `mods` folder.

## Publish an update

1. Change the version in `src/versione.h`.
2. Run `src\compila-setup.bat`.
3. Create a release tagged `vX.Y.Z` with both files from `dist`, keeping their names.

## Tested on

The Steam version, on Windows 11. Ubisoft Connect and Epic Games were only tested with simulated installs. If something does not work there, please open an issue.

## License

The source code is released under the [MIT License](LICENSE). The license does not cover the artwork of Evie Frye or the game files inside the included mods, which belong to Ubisoft.

This is an unofficial fan project, not affiliated with Ubisoft. Assassin's Creed is a trademark of Ubisoft.
