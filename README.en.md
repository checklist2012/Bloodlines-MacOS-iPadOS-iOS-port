[Русский](README.md) | **English**

<p align="center">
  <img src="assets/branding/AppIcon.png" width="220" alt="Bloodlines">
</p>

<h1 align="center">Bloodlines</h1>

<p align="center">
  <strong>Bloodlines on Mac. Native, powered by Metal.</strong><br>
  Native ARM64 port of Vampire: The Masquerade – Bloodlines for macOS.
</p>

<p align="center">
  <strong><a href="https://github.com/checklist2012/Bloodlines-MacOS-iPadOS-iOS-port/blob/ipad-port/README.en.md">Open the iPhone and iPad version (iOS / iPadOS) →</a></strong><br>
  <a href="https://github.com/checklist2012/Bloodlines-MacOS-iPadOS-iOS-port/releases">View releases →</a>
</p>

**Minimum OS: macOS 26.0, Apple Silicon.** The mobile version requires iOS / iPadOS 26.0 or later.

Based on [Bloodlines-MacOS-Metal](https://github.com/Alyx-ML/Bloodlines-MacOS-Metal). Static recompilation of the original x86 DLLs to native Apple Silicon, with Direct3D 9 translated to Metal.

## Gameplay demo

Gameplay recorded on macOS.

![Bloodlines on Mac](assets/demo/macos-gameplay.gif)

[Watch the video (MP4)](assets/demo/macos-gameplay.mp4)

## Installation

**[Download Bloodlines.app.zip for macOS (Proton Drive) →](https://drive.proton.me/urls/RRGGKYT740#GKRhJKVk12dt)**

1. Download `Bloodlines.app.zip` for Apple Silicon Mac.
2. Extract the application and move it to Applications.
3. Copy your licensed game files into `~/Library/Application Support/Bloodlines/Game` or select your game folder on first launch.

Prebuilt packages are hosted on Proton Drive, not in GitHub Releases. Use only builds and files you are authorized to use.

## Build from source

Requirements: Apple Silicon Mac with macOS 26+, Xcode, Homebrew LLVM, LDC, Python 3 and Git. Required DLL/ASI hashes must match [modules/hashes.txt](modules/hashes.txt). Unsupported inputs must not be forced past validation.

```sh
git clone --recursive https://github.com/checklist2012/Bloodlines-MacOS-iPadOS-iOS-port.git Bloodlines-MacOS-Metal
cd Bloodlines-MacOS-Metal
brew install llvm ldc
export LLVM="$(brew --prefix llvm)/bin"
sh tools/build_tools.sh
sh tools/rebuild_all.sh "$HOME/Downloads/VtMBUP"
sh tools/build_runtime.sh
sh tools/link_boot.sh
```

To package a local macOS application with the project icon:

```sh
sh tools/package_macos.sh
open build/macos/app
```

This produces `Bloodlines.app` and `Bloodlines.app.zip`. On first launch choose your game folder, or copy your data into `~/Library/Application Support/Bloodlines/Game`. The archive contains privately recompiled game code; do not publish it.

At startup the port repairs MOUSE1 / Fire, MOUSE2 / Alt Fire and F / Feed in a local writable config, including read-only files. Original game files are unchanged. After the one-time bootstrap, Gothic settings use normal game input; menu changes are not overwritten until the next launch. The built-in input recovery also fills missing MOUSE1, MOUSE2 and F action bits in the player command during captured gameplay, while respecting the original input suppression mask. On Mac: `BL_COMBAT_RECOVERY=0` disables this fallback, `BL_REPAIR_COMBAT=0` disables config repair, and `BL_INPUT_TRACE=1` enables extra diagnostics. When updating an older build, retranslate both `client` and `vampire`. For an empty server inventory, the port attempts to restore the normal basic kit once through the game’s inventory methods, without granting extra loot; `BL_INVENTORY_RECOVERY=0` disables the recovery. Actual repairs are logged with `[inventory]`; section counts require `BL_INPUT_TRACE=1`. For Python diagnostics use `BL_PYTHON_TRACE=1` and `BL_PYTHON_PROBE=1`. Selected disciplines use the native activation command with their actual game ID by default; `BL_DISCIPLINE_COMMAND=0` restores the original `+attack2` route. Without a selected discipline, MOUSE2 remains unchanged. Basic inventory recovery waits for the player and item definitions, not a tick counter.

## Run

```sh
cd build/tests
BL_WINDOW=1 ./boot "$HOME/Downloads/VtMBUP"
```

The runtime automatically launches Unofficial Patch if its directory is present. Saves and settings are stored in `~/Library/Application Support/Vampire The Masquerade - Bloodlines/`.

## Performance

Metal resource retention is bounded. The desktop visual effects remain enabled. Tune `BL_GPU_CACHE_FRAMES` (64–600) and `BL_GPU_SPARE_LIMIT` (16–64) if needed. These are experimental performance settings, not measured FPS guarantees. Other controls and effects are documented in the technical reference.

The first-person body is an experimental Gameplay option, disabled by default for stability; enable it manually after testing.

## Development

- [macOS technical reference and graphics options](docs/MACOS-REFERENCE.md)
- [Porting notes](PORTING_LOG.md)
- [Supported SHA-256 values](modules/hashes.txt)

The game and trademarks belong to their respective owners; this is an unofficial compatibility project.

## Artwork credits

Logo artwork by **zer0h**. Used here on a fair-use basis as project identification; all rights remain with their respective owners.
