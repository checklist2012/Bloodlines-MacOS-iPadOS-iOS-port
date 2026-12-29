[Русский](README.md) | **English**

<p align="center">
  <img src="assets/branding/AppIcon.png" width="220" alt="Bloodlines">
</p>

<h1 align="center">Bloodlines</h1>

<p align="center">
  <strong>Bloodlines on iOS / iPadOS. Native, without JIT.</strong><br>
  Native ARM64 port of Vampire: The Masquerade – Bloodlines for iOS / iPadOS.
</p>

<p align="center">
  <strong><a href="https://github.com/checklist2012/Bloodlines-MacOS-iPadOS-iOS-port/blob/main/README.en.md">Open the Mac version (macOS) →</a></strong><br>
  <a href="https://github.com/checklist2012/Bloodlines-MacOS-iPadOS-iOS-port/releases">View releases →</a>
</p>

**Minimum OS: iOS / iPadOS 26.0 (arm64).** One universal IPA for iPhone and iPad. Physical iPhone testing is still pending.

Native ARM64 / Metal runtime for your own legally obtained copy of the 2004 game. Based on [Bloodlines-MacOS-Metal](https://github.com/Alyx-ML/Bloodlines-MacOS-Metal). Static recompilation, no JIT or jailbreak required by the runtime. Tested in development on iPad A16; this release is a **candidate**, not a device-certified stable build.

**The repository contains no game files or recompiled game code.**

## Gameplay demo

Gameplay recorded on an iPad A16.

![Bloodlines on iPad](assets/demo/ipad-gameplay.gif)

[Watch with sound (MP4)](assets/demo/ipad-gameplay.mp4)

## Installation

**[Download Bloodlines.ipa for iOS / iPadOS (Proton Drive) →](https://drive.proton.me/urls/BSY5768YSW#xe0xgNvkwTqD)**

1. Download the universal iPhone / iPad `.ipa`.
2. Install it through your usual signing workflow or import it into LiveContainer.
3. Open Bloodlines once and copy your licensed game files into the Game folder.
4. Tap Start.

Prebuilt packages are hosted on Proton Drive, not in GitHub Releases. Use only builds and files you are authorized to use.

## 1. Build on your Mac

Requirements: Apple Silicon Mac, Xcode with iPhoneOS SDK 26 or newer, Homebrew, Python 3, Git, and your own supported GOG game data. Unofficial Patch 11.1 is preferred; certain 12.0 DLLs are also supported, but Windows Loader.exe fixes are not automatically reproduced.

```sh
git clone --recursive -b ipad-port https://github.com/checklist2012/Bloodlines-MacOS-iPadOS-iOS-port.git Bloodlines-iPadOS
cd Bloodlines-iPadOS
brew install llvm ldc
export LLVM="$(brew --prefix llvm)/bin"
xcode-select -p
xcrun --sdk iphoneos --show-sdk-version
```

Set your actual game directory. Before compiling, **every required module must have a matching SHA-256** in [modules/hashes.txt](modules/hashes.txt). Different DLL builds may contain different addresses and must not be forced past this validation.

```sh
GAME="$HOME/Downloads/VtMBUP"
python3 tools/check_game_hashes.py "$GAME"
sh tools/build_ios.sh "$GAME"
open build/ios/app
```

The build converts each supported DLL/ASI to ARM64, links the runtime and produces:

- `build/ios/app/Bloodlines.app`
- `build/ios/app/Bloodlines.ipa`

The IPA defaults to unsigned for your normal signing/import workflow. It does not contain game data; copy that separately. Keep the locally linked files private. For a runtime-only update with unchanged validated modules/toolchain, use:
```sh
git pull --ff-only
export LLVM="$(brew --prefix llvm)/bin"
REUSE_MODULES=1 sh tools/build_ios.sh "$HOME/Downloads/VtMBUP"
```
For a new DLL version, translator change or first build, omit `REUSE_MODULES`.

## 2. Install and copy your game data

Import the locally built IPA in your already configured LiveContainer or use normal compatible device signing. Open Bloodlines once but do not press Start. The app creates its Documents/Game directory.

With regular installation: Files → On My iPhone/iPad → Bloodlines → Game.

With LiveContainer: use the **data container belonging to Bloodlines**, rather than LiveContainer's own Documents/Game folder. In Files, locate LiveContainer's per-app data storage; its layout can vary by version. A typical nested layout is `LiveContainer/Data/Application/<Bloodlines container>/Documents/Game` (some versions expose the data folders under a different parent). Use the container created at first launch; never copy into another app's container or move existing saves. The launcher reports the relative game path it selected.

The game root must look like this:

```text
Documents/
├── Game/
│   ├── Bin/
│   ├── Vampire/
│   │   ├── maps/
│   │   ├── cfg/
│   │   └── ...
│   ├── Unofficial_Patch/
│   │   ├── maps/
│   │   ├── cfg/
│   │   └── ...
│   └── (rest of your original game installation)
├── Saves/                     (created by the app)
└── vamplog.txt                (created when Start is tapped)
```

Copy your game installation as-is; do not rename directories to lower case or create empty patch folders. Game and Games are recognized, including one extra enclosing folder. The launcher reports **Unofficial Patch detected** and adds `-game Unofficial_Patch` when the real mod tree is present. If not detected, fix the directory layout before starting; the base game is the fallback.

## 3. Play

- Left side: floating movement joystick; right side: floating look joystick.
- The 1–4 row above the action panel sends the corresponding number keys. WASD toggles the optional movement buttons. Feed = F, Fire/Alt = mouse buttons, Inv = I.
- Audio is enabled by default. Choose a 30 or 60 FPS cap before Start; 30 is a useful option for consistent frame times on A16.
- Developer console is enabled by default (`-console`). Tap **~** to toggle it, then **Keys** to type using the iPad keyboard.
- For character names, terminals or keypads, select the in-game text field first, then tap **Keys**.
- First launch installs touch action bindings in the writable config once. Subsequent in-game rebinding is preserved. The runtime skips startup movie playback; this does not remove in-game story cinematics.

At startup the port repairs MOUSE1 / Fire, MOUSE2 / Alt Fire and F / Feed in a local writable config, including read-only files. Original game files are unchanged. After the one-time bootstrap, Gothic settings use normal game input; menu changes are not overwritten until the next launch. The built-in input recovery also fills missing MOUSE1, MOUSE2 and F action bits in the player command during captured gameplay, while respecting the original input suppression mask. On Mac: `BL_COMBAT_RECOVERY=0` disables this fallback, `BL_REPAIR_COMBAT=0` disables config repair, and `BL_INPUT_TRACE=1` enables extra diagnostics. When updating an older build, retranslate both `client` and `vampire`. For an empty server inventory, the port attempts to restore the normal basic kit once through the game’s inventory methods, without granting extra loot; `BL_INVENTORY_RECOVERY=0` disables the recovery. Actual repairs are logged with `[inventory]`; section counts require `BL_INPUT_TRACE=1`. For Python diagnostics use `BL_PYTHON_TRACE=1` and `BL_PYTHON_PROBE=1`. Selected disciplines use the native activation command with their actual game ID by default; `BL_DISCIPLINE_COMMAND=0` restores the original `+attack2` route. Without a selected discipline, MOUSE2 remains unchanged. Basic inventory recovery waits for the player and item definitions, not a tick counter.

## 4. Crash reports and troubleshooting

After a crash, reopen Bloodlines **without pressing Start** and tap **Share last log**. Or copy `vamplog.txt` from the app's Documents folder. The previous run is kept as `vamplog.previous.txt`. For an abrupt termination without a logged exception, also check Settings → Privacy & Security → Analytics & Improvements → Analytics Data for the matching app/LiveContainer crash or JetsamEvent. Remove personal identifiers before sharing if desired.

To enable verbose heap/thread tracing, create `verbose-log.txt` in Documents before starting.

Back up Documents/Saves before upgrading. No need to recopy the game for a runtime-only update when the data container is preserved.

The first-person body is an experimental Gameplay option, disabled by default for stability; enable it manually after testing.

## Development

- [iPadOS technical build and diagnostics](ios/README.md)
- [Original macOS instructions (archived)](docs/UPSTREAM-MACOS.md)
- [Porting notes](PORTING_LOG.md)
- [Supported module SHA-256 values](modules/hashes.txt)

The game and its trademarks belong to their respective owners; this is an unofficial compatibility project.

## Artwork credits

Logo artwork by **zer0h**. Used here on a fair-use basis as project identification; all rights remain with their respective owners.
