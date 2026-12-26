# Syndicate Mod Manager

A small mod manager for Assassin's Creed Syndicate on Windows. Native C, no dependencies.

![Syndicate Mod Manager](docs/screenshot.png)

## Install

Download `SyndicateModManager-Setup.exe` from [Releases](../../releases/latest) and run it. It needs 64-bit Windows 10 (2018 or later) or Windows 11, and no administrator rights. The program is not signed, so Windows may show an "unknown publisher" warning.

## What it does

- Finds the game by itself: Steam, Ubisoft Connect and Epic Games, on any drive.
- Turns mods on and off, and keeps the original files so you can always go back.
- Imports mods from `.zip`, `.7z`, `.rar`, `.forge` and `.data`.
- Updates itself. New versions are downloaded from this repository's releases, checked against the SHA-256 published by GitHub, and installed when you press **Update** or close the program.

Close the game before pressing **Apply**.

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

## Notes

Unofficial fan project, not affiliated with Ubisoft. Assassin's Creed and its artwork belong to Ubisoft.
