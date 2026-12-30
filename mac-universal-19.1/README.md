# Planetary Studio 19.6.1 for macOS

## Changes since 19.1

- Final Touch adds non-destructive Dodge, Burn and local erasing. Choose a free brush, a luminance range with adjustable blur or a balanced local mask. Preview the mask, undo strokes, adjust Burn chroma compensation and blend with Mix.
- Set orientation before retouching. A geometry change suspends strokes until the original geometry returns. The connector accepts signed fractional rotation in degrees and keeps the previous rotation controls.
- Includes RGB Align, automatic stacking controls, frame checks, AVI handling, updated color analysis and the Jupiter palette.
- [Planetary Studio MCP](connector/) exposes 72 tools over local stdio. Enable MCP in the app and grant folders for the current session when using file commands. The connector is distributed separately from the app. Building the app does not register it.
- Local QA drivers and private sample files are excluded. The legacy import choices `jupiter` and `moon` keep their schema and report unavailable in this build. Use `picker` or `open_path` for your own data.

## Build

Run `./mac-universal-19.1/build.sh` from the repository root on macOS with Xcode Command Line Tools, CMake 3.21 or later and Python 3. The deployment target is macOS 12.

The macos-arm64-release preset builds both architectures for the application target. The first build downloads the arm64 and x86_64 Python runtimes, NumPy and Pillow pinned in `runtime.lock.json`. The staging script checks SHA-256 before extraction and caches the files under `build/`. Color Families uses the bundled runtime for the active architecture.

The build verifies both architectures and the local ad hoc signature. It writes `dist/Planetary Studio.app` and both guides under this directory. Move an existing output bundle before rebuilding.

### Archived 19.1 guides

[English guide](manual/Planetary_Studio_Manual_19.1_EN.pdf) · [Manuale italiano](manual/Planetary_Studio_Manual_19.1_IT.pdf)

Page 16 covers Color Families and how adjustments carry over when recalculating a stack from the same SER.
