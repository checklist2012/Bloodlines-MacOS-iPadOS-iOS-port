# Experimental iPadOS target (A16, iPadOS 27.0.1)

This branch is an experimental iPad port. The D3 build has reached the game menu and character-creation map on an A16 iPad; D4 has been reported working on device; D5 changes still require device verification. No translated game code or assets are included. Keep all generated binaries and game data private and obey the upstream project's terms. The upstream macOS target remains the default.

## On your Mac
Install Xcode with a device SDK that supports iPadOS 27.0.1 and select it using xcode-select. Install Homebrew LLVM and LDC. Python 3 is required for translation.

```sh
git clone --recursive -b ipad-port https://github.com/checklist2012/Bloodlines-iPadOS-test.git Bloodlines-iPadOS
cd Bloodlines-iPadOS
brew install llvm ldc
export LLVM="$(brew --prefix llvm)/bin"
sh tools/build_tools.sh
sh tools/build_ios_probe.sh
```

The probe produces `build/ios/probe/BloodlinesProbe.ipa` (unsigned by default; needs regular signing). It uses the actual VM implementation and synthetic LLasm arithmetic fixture to test guest-address roundtrips, allocation, direct and indirect cdecl plus stdcall, Metal 4 capabilities and BC compression. It contains no game data. Install with a normal signing workflow, launch on a physical iPad without a debugger, record the displayed result and repeat cold starts. If the probe fails, do not proceed to the full runtime until resolved.

Full game build, after the probe succeeds:

```sh
sh tools/build_ios.sh "/path/to/your/supported/GOG/Bloodlines"
```

This re-runs pinned-hash translation for iOS, compiles the iOS runtime, links all translated module objects into the executable and produces `build/ios/app/Bloodlines.ipa`. It never uploads the inputs or output. The original game files must match modules/hashes.txt; this branch does not relax hashes. Host tools are shared, native objects are isolated in build/ios.

For runtime-only changes, if every module was already translated for iOS from the
same supported files and the same toolchain, reuse those objects:
```sh
REUSE_MODULES=1 sh tools/build_ios.sh "/path/to/your/supported/GOG/Bloodlines"
```
Do not use this option after changing module patches, DLL versions or the translator.

The IPA is unsigned by default, not directly installable. Use your normal development signing or sideloading flow. The script can instead sign during packaging if you already have an installed signing identity, matching mobile provisioning profile and a file of entitlements authorized by that profile:
```sh
SIGN_IDENTITY="Apple Development: YOUR NAME (TEAM)" \
PROFILE="/path/to/profile.mobileprovision" \
ENTITLEMENTS="/path/to/entitlements.plist" \
BUNDLE_ID="your.registered.bundle.id" \
sh tools/build_ios.sh "/path/to/your/supported/GOG/Bloodlines"
```
Never commit certificates, profiles or generated IPAs. Enable Developer Mode for development installation if requested by iPadOS. No JIT, jailbreak, TrollStore, private entitlements or debug-assisted execution is required by this design.

In Files → On My iPad → Bloodlines, copy the original game data into `Game` (or `Games`) so `Vampire` and the optional `Unofficial_Patch` mod tree sit beside each other. One extra enclosing directory is supported. The launcher reports whether UP data was found; an empty patch folder or save overlay is not a patch installation. Start the app. In play, touch the left half for a floating movement stick and the right half for a floating look stick; both disappear on release. The WASD toggle shows the old movement buttons; Inv sends I. Menu touches retain absolute pointer control. Other action buttons and controller mapping remain. Tap the in-game text field first, then **Keys** in the top-right to open the iPad keyboard for character names, game terminals and codes; use the accessory Enter or Done to submit or hide it. Text is Windows ANSI (ASCII and Windows-1252); unsupported Unicode is not transmitted. The game owns the text field, so the keyboard is opened manually rather than by guessing VGUI focus. The game uses a UIKit-managed Metal layer and a RemoteIO audio backend candidate. Saving is routed to Documents/Saves; keep app data backed up.

The compatibility startup enables sound by default, skips the intro movies,
and switches off desktop-oriented shader prefetch, effects and frame pacing. D5 drops stale presentation jobs across scene changes, pauses the guest at a completed frame boundary and restarts RemoteIO when active. Audio is gated until the guest processes focus again. D4 also disables temporal scaling and per-character motion history, skips the disabled compass map scan, caches font metrics and records waits longer than one second.
Disable the audio switch before Start to isolate sound-related problems. The console switch adds `-console`; select 30 or 60 FPS. RC1 limits texture cache retention, disables optional BSP/lightmap enhancement passes and installs default touch bindings once.
The startup also tries `-heapsize 393216` (384 MiB; engine support is not yet
verified). An optional plain-text `heap-kib.txt` in Documents overrides this
hint, from 204800 to 524288 KiB. The runtime logs guest arena sizes and the
guest stack when the engine presents a fatal message.
Guest reservations no longer zero uncommitted pages and the renderer drains
autoreleased temporaries within its long-lived worker thread. If the device
does not support BC textures, legacy DXT textures are decoded to BGRA8.

## Diagnostics on iPad

Press Start to begin a new log in Files → On My iPad → Bloodlines →
`vamplog.txt`. The prior run is retained as `vamplog.previous.txt`. The log is
written directly from stdout/stderr, records startup phases, module initialization,
guest heap information, Metal/audio setup, periodic available process memory,
and best-effort fatal signal details. Reopening the app without pressing Start
does not rotate the log. Share the log after a crash, even if it ends abruptly.
OS termination (for example memory pressure / watchdog) may not execute any
crash handler; the last successful phase and corresponding iPadOS Analytics
report are useful in that case. Logs remain local; this build redirects the
runtime's standard streams to the log rather than the device console. Use Share last log on the launch screen to share a snapshot. Full
per-import tracing is deliberately not enabled by default to avoid excessive
logging overhead during gameplay.

## What is not verified yet
- Full RC1 device build, signing and repeatable on-device testing. Earlier builds were tested on iPad A16.
- 4 GiB guest address window placement across repeated cold launches, memory pressure and larger game image.
- All translated modules loading, D3D9 shaders and BC texture upload, game menus/save, audio interruptions, controller/touch coexistence, and app suspend/resume. The probe checks BC support; the runtime includes a software DXT fallback for unsupported BC textures.
- Host regression tests on macOS and fidelity/performance on A16. The optional FSR 4 dependency is not linked and enhancements are disabled initially.
- This is not a permanent install and there is no unsigned executable-memory bypass. If the platform cannot satisfy a runtime invariant, diagnose it rather than bypassing signing or pointer checks.
- No promise of a working full-game IPA until compilation and device tests are supplied.

Please report complete build errors and vamplog.txt if the revised character-creation load still stalls.
