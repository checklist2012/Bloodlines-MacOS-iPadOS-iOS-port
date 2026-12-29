#!/bin/sh
# Package the user's privately compiled ARM64 boot executable as a local macOS app.
# Does not fetch, bundle, or publish game data.
set -eu
HERE="$(cd "$(dirname "$0")/.." && pwd)"
BOOT="$HERE/build/tests/boot"
OUT="$HERE/build/macos/app"
APP="$OUT/Bloodlines.app"
if [ ! -x "$BOOT" ]; then
    echo "Missing $BOOT: build the pinned DLLs, runtime and boot first." >&2
    exit 1
fi
test "$(uname -s)" = Darwin || { echo "macOS is required for packaging." >&2; exit 1; }
mkdir -p "$OUT"
rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources/fonts"
cp "$BOOT" "$APP/Contents/MacOS/boot"
{ git -C "$HERE" rev-parse --short HEAD 2>/dev/null || printf "unknown\n"; } > "$APP/Contents/Resources/build-id.txt"
cp "$HERE/assets/fonts/"* "$APP/Contents/Resources/fonts/"
# Optional, locally generated assets stay in the standard signed resource directory.
for name in hires textures; do
    if [ -d "$HERE/build/$name" ]; then ditto "$HERE/build/$name" "$APP/Contents/Resources/$name"; fi
done
if [ -d "$HERE/build/fsr4_assets" ]; then ditto "$HERE/build/fsr4_assets" "$APP/Contents/Resources/fsr4_assets"; fi
cat > "$APP/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>Bloodlines</string>
<key>CFBundleIdentifier</key><string>org.local.bloodlines.macos</string>
<key>CFBundleName</key><string>Bloodlines</string>
<key>CFBundleDisplayName</key><string>Bloodlines</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>1.0.2</string>
<key>CFBundleVersion</key><string>10</string>
<key>LSMinimumSystemVersion</key><string>26.0</string>
<key>CFBundleIconFile</key><string>AppIcon.icns</string>
<key>NSHighResolutionCapable</key><true/>
</dict></plist>
PLIST
cat > "$APP/Contents/MacOS/Bloodlines" <<'LAUNCH'
#!/bin/sh
set -eu
BIN="$(cd "$(dirname "$0")" && pwd)"
DATA="$HOME/Library/Application Support/Bloodlines"
DEFAULT="$DATA/Game"
mkdir -p "$DEFAULT"
GAME="${1:-$DEFAULT}"
if [ ! -d "$GAME/Vampire" ]; then
    GAME="$(osascript -e 'POSIX path of (choose folder with prompt "Select your licensed Bloodlines game folder (containing Vampire and Bin)")')" || exit 0
fi
if [ ! -d "$GAME/Vampire" ]; then
    osascript -e 'display alert "Game folder not found" message "Select the folder containing Vampire and Bin."' >/dev/null
    exit 1
fi
export BL_WINDOW="${BL_WINDOW:-1}"
export BL_BUNDLE_RESOURCES="$BIN/../Resources"
cd "$BIN"
exec >"$DATA/vamplog.txt" 2>&1
printf "[launcher] bundle: %s | build: %s\n" "$BIN/../.." "$(cat "$BIN/../Resources/build-id.txt")"
exec "$BIN/boot" "$GAME"
LAUNCH
chmod +x "$APP/Contents/MacOS/Bloodlines"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
mkdir "$TMP/AppIcon.iconset"
for n in 16 32 128 256 512; do
    sips -z "$n" "$n" "$HERE/assets/branding/AppIcon.png" --out "$TMP/AppIcon.iconset/icon_${n}x${n}.png" >/dev/null
    double=$((n*2))
    sips -z "$double" "$double" "$HERE/assets/branding/AppIcon.png" --out "$TMP/AppIcon.iconset/icon_${n}x${n}@2x.png" >/dev/null
done
iconutil -c icns "$TMP/AppIcon.iconset" -o "$APP/Contents/Resources/AppIcon.icns"
plutil -lint "$APP/Contents/Info.plist"
codesign --force --sign - "$APP/Contents/MacOS/boot"
codesign --force --sign - "$APP"
codesign --verify --strict "$APP"
ditto -c -k --sequesterRsrc --keepParent "$APP" "$OUT/Bloodlines.app.zip"
echo "Local app: $APP"
echo "Local archive: $OUT/Bloodlines.app.zip (keep private)"
