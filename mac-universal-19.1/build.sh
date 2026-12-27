#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
app="$PWD/mac-universal-19.1/dist/Planetary Studio.app"
if [ -e "$app" ]; then echo "Move the existing dist bundle before rebuilding." >&2; exit 1; fi
python3 mac-universal-19.1/prepare_runtime.py
mkdir -p "$app/Contents/MacOS"
cat > "$app/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleName</key><string>Planetary Studio</string>
<key>CFBundleExecutable</key><string>PlanetaryStudioBlink</string>
<key>CFBundleIdentifier</key><string>it.elio.planetarystudio.rc</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>LSMinimumSystemVersion</key><string>12.0</string>
<key>CFBundleVersion</key><string>19.1</string>
<key>CFBundleShortVersionString</key><string>1.0</string>
<key>NSHighResolutionCapable</key><true/>
<key>CFBundleIconFile</key><string>AppIcon</string>
</dict></plist>
PLIST
xcrun clang++ -arch arm64 -arch x86_64 -mmacosx-version-min=12.0 -Werror=unguarded-availability-new -std=c++20 -O3 -fobjc-arc -Iinclude src/ser_reader.cpp mac-universal-19.1/Blink.mm -framework AppKit -framework AVFoundation -framework ImageIO -framework CoreVideo -framework CoreMedia -framework QuartzCore -framework Accelerate -lz -Wno-deprecated-declarations -o "$app/Contents/MacOS/PlanetaryStudioBlink"
mkdir -p "$app/Contents/Resources"
cp mac-universal-19.1/artwork/AppIcon.icns "$app/Contents/Resources/AppIcon.icns"
mkdir -p "$app/Contents/Resources/palettes"
cp mac-universal-19.1/palettes/{Jupiter.cube,Saturn.txt,Mars.txt} "$app/Contents/Resources/palettes/"
cp "mac-universal-19.1/Processing Presets.plist" "$app/Contents/Resources/"
cp mac-universal-19.1/manual/*.pdf "$app/Contents/Resources/"
for a in arm64 x86_64; do
 dst="$app/Contents/Resources/$a"
 if [ ! -d "$dst" ]; then ditto "build/runtime-19.1/$a" "$dst"; fi
 cp mac-universal-19.1/analyze.py "$dst/"
done
codesign --force --sign - "$app"
cp mac-universal-19.1/manual/*.pdf mac-universal-19.1/dist/
lipo "$app/Contents/MacOS/PlanetaryStudioBlink" -verify_arch arm64 x86_64
codesign --verify --deep --strict --all-architectures "$app"

