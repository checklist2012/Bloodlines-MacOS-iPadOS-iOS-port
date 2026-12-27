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
  <a href="https://github.com/checklist2012/Bloodlines-iPadOS-test/blob/main/README.en.md"><kbd>&nbsp; macOS · Mac &nbsp;</kbd></a>
  &nbsp;
  <a href="https://github.com/checklist2012/Bloodlines-iPadOS-test/blob/ipad-port/README.en.md"><kbd>&nbsp; iOS / iPadOS · iPhone &amp; iPad &nbsp;</kbd></a>
  &nbsp;
  <a href="https://github.com/checklist2012/Bloodlines-iPadOS-test/releases"><kbd>&nbsp; Releases &nbsp;</kbd></a>
</p>

**Minimum OS: macOS 26.0, Apple Silicon.** The mobile version requires iOS / iPadOS 26.0 or later.

Based on [Bloodlines-MacOS-Metal](https://github.com/Alyx-ML/Bloodlines-MacOS-Metal). Static recompilation of the original x86 DLLs to native Apple Silicon, with Direct3D 9 translated to Metal.

## Installation

Author-provided builds (when available): **Proton Drive** — <!-- Insert Proton Drive link here -->

1. Download `Bloodlines.app.zip` for Apple Silicon Mac.
2. Extract the application and move it to Applications.
3. Copy your licensed game files into `~/Library/Application Support/Bloodlines/Game` or select your game folder on first launch.

Full game packages are not published in GitHub Releases. Use only builds and files you are authorized to use.

## Build from source

Requirements: Apple Silicon Mac with macOS 26+, Xcode, Homebrew LLVM, LDC, Python 3 and Git. Required DLL/ASI hashes must match [modules/hashes.txt](modules/hashes.txt). Unsupported inputs must not be forced past validation.

```sh
git clone --recursive https://github.com/checklist2012/Bloodlines-iPadOS-test.git Bloodlines-MacOS-Metal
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

## Run

```sh
cd build/tests
BL_WINDOW=1 ./boot "$HOME/Downloads/VtMBUP"
```

The runtime automatically launches Unofficial Patch if its directory is present. Saves and settings are stored in `~/Library/Application Support/Vampire The Masquerade - Bloodlines/`.

## Performance

Metal resource retention is bounded. The desktop visual effects remain enabled. Tune `BL_GPU_CACHE_FRAMES` (64–600) and `BL_GPU_SPARE_LIMIT` (16–64) if needed. These are experimental performance settings, not measured FPS guarantees. Other controls and effects are documented in the technical reference.

## Development

- [macOS technical reference and graphics options](docs/MACOS-REFERENCE.md)
- [Porting notes](PORTING_LOG.md)
- [Supported SHA-256 values](modules/hashes.txt)

The game and trademarks belong to their respective owners; this is an unofficial compatibility project.

## Artwork credits

Logo artwork by **zer0h**. Used here on a fair-use basis as project identification; all rights remain with their respective owners.
