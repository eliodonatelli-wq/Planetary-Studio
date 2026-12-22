#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
app="$PWD/release_rc_build9/Planetary Studio.app"
mkdir -p "$app/Contents/MacOS"
cat > "$app/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleName</key><string>Planetary Studio</string>
<key>CFBundleExecutable</key><string>PlanetaryStudioBlink</string>
<key>CFBundleIdentifier</key><string>it.elio.planetarystudio.rc</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleVersion</key><string>9</string>
<key>CFBundleShortVersionString</key><string>1.0</string>
<key>NSHighResolutionCapable</key><true/>
<key>CFBundleIconFile</key><string>AppIcon</string>
</dict></plist>
PLIST
xcrun clang++ -std=c++20 -O3 -fobjc-arc -Iinclude src/ser_reader.cpp release_rc_build9/Blink.mm -framework AppKit -framework AVFoundation -framework ImageIO -framework CoreVideo -framework CoreMedia -framework QuartzCore -framework Accelerate -lz -Wno-deprecated-declarations -o "$app/Contents/MacOS/PlanetaryStudioBlink"
mkdir -p "$app/Contents/Resources"
cp release_rc_build9/artwork/AppIcon.icns "$app/Contents/Resources/AppIcon.icns"
mkdir -p "$app/Contents/Resources/palettes"
cp release_rc_build9/palettes/{Jupiter.cube,Saturn.txt,Mars.txt} "$app/Contents/Resources/palettes/"
cp "release_rc_build9/Processing Presets.plist" "$app/Contents/Resources/"
codesign --force --sign - "$app"
