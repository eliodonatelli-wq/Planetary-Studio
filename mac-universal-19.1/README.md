# Planetary Studio 19.1 for macOS

Run `./mac-universal-19.1/build.sh` from the repository root on macOS with Xcode Command Line Tools and Python 3. The deployment target is macOS 12.

The first build downloads the arm64 and x86_64 Python runtimes, NumPy and Pillow pinned in `runtime.lock.json`. The staging script checks SHA-256 before extraction and caches the files under `build/`. Color Families uses the bundled runtime for the active architecture.

The build verifies both architectures and the local ad hoc signature. It writes `dist/Planetary Studio.app` and both guides under this directory. Move an existing output bundle before rebuilding.

[English guide](manual/Planetary_Studio_Manual_19.1_EN.pdf) · [Manuale italiano](manual/Planetary_Studio_Manual_19.1_IT.pdf)

Page 16 covers Color Families and how adjustments carry over when recalculating a stack from the same SER.
