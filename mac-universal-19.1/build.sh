#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
app="$PWD/mac-universal-19.1/dist/Planetary Studio.app"
if [ -e "$app" ]; then echo "Move the existing dist bundle before rebuilding." >&2; exit 1; fi
python3 mac-universal-19.1/prepare_runtime.py
mkdir -p "$app/Contents/MacOS"
cp mac-universal-19.1/Info.plist "$app/Contents/"
(
 cd mac-universal-19.1
 mkdir -p .local/tmp .local/cache
 export TMPDIR="$PWD/.local/tmp" CLANG_MODULE_CACHE_PATH="$PWD/.local/cache"
 cmake --preset macos-arm64-release
 cmake --build --preset macos-arm64-release --parallel 2
)
mkdir -p "$app/Contents/Resources"
cp mac-universal-19.1/artwork/AppIcon.icns "$app/Contents/Resources/AppIcon.icns"
mkdir -p "$app/Contents/Resources/palettes"
cp mac-universal-19.1/palettes/{Jupiter.cube,Saturn.txt,Mars.txt} "$app/Contents/Resources/palettes/"
cp "mac-universal-19.1/Processing Presets.plist" "$app/Contents/Resources/"
cp mac-universal-19.1/manual/Planetary_Studio_19.6.1_{IT,EN}.pdf "$app/Contents/Resources/"
kit="$app/Contents/Resources/PluginKit"
mkdir -p "$kit/connector"
cp mac-universal-19.1/PluginKit/manage.py "$kit/"
for resource in .codex-plugin/plugin.json plugin.json mcp.json server.py colors.json details.json \
  assets/planetary-studio.png skills/planetary-stacking-plugin-test/{SKILL.md,references/colore.md}; do
  mkdir -p "$kit/connector/$(dirname "$resource")"
  cp "mac-universal-19.1/connector/$resource" "$kit/connector/$resource"
done
for a in arm64 x86_64; do
 dst="$app/Contents/Resources/$a"
 if [ ! -d "$dst" ]; then ditto "build/runtime-19.1/$a" "$dst"; fi
 cp mac-universal-19.1/analyze.py "$dst/"
done
codesign --force --sign - "$app"
cp mac-universal-19.1/manual/Planetary_Studio_19.6.1_{IT,EN}.pdf mac-universal-19.1/dist/
(cd mac-universal-19.1 && ctest --preset macos-arm64-release)
