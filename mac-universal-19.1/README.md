# Planetary Studio 19.6.1 for macOS · Installer02

## Changes since 19.1

- Final Touch adds non-destructive Dodge, Burn and local erasing. Choose a free brush, a luminance range with adjustable blur or a balanced local mask. Preview the mask, undo strokes, adjust Burn chroma compensation and blend with Mix.
- Set orientation before retouching. A geometry change suspends strokes until the original geometry returns. The connector accepts signed fractional rotation in degrees and keeps the previous rotation controls.
- Includes RGB Align, automatic stacking controls, frame checks, AVI handling, updated color analysis and the Jupiter palette.
- [Planetary Studio MCP](connector/) exposes 72 tools over local stdio. Enable MCP in the app and grant folders for the current session when using file commands. The app now includes the connector. Registration requires explicit confirmation.
- Local QA drivers and private sample files are excluded. The legacy import choices `jupiter` and `moon` keep their schema and report unavailable in this build. Use `picker` or `open_path` for your own data.

## Installer02

[Manuale italiano (PDF)](manual/Planetary_Studio_19.6.1_IT.pdf) · [English guide (PDF)](manual/Planetary_Studio_19.6.1_EN.pdf)

The earlier [19.6.1 source snapshot](https://github.com/eliodonatelli-wq/Planetary-Studio/tree/cc02371c1c498fa50edcd9578b950b070fd6ba46/mac-universal-19.1) kept the plugin separate and included the 19.1 guides. Installer02 keeps the app version at 19.6.1 and the plugin version at 1.0.0.

1. Save your work and quit ChatGPT Desktop completely. Open **MCP Folders** in Planetary Studio. Choose **Installa plugin ChatGPT…** for first use or **Aggiorna plugin ChatGPT…** for an existing installation, including Installer01.
2. Confirm and check **Stato e versione plugin ChatGPT…** for **runtime incluso · avvio diretto**. Installer02 writes absolute executable and script paths for the current user. Run Update again after relocating the home directory.
3. Reopen [ChatGPT Desktop](https://chatgpt.com/download/), turn MCP green in Planetary Studio and select **@Planetary Studio MCP** in a new regular chat. Ask “Run ping and read the status without opening any files.” Expect PONG and a status response. Folder grants are optional.
4. To remove the plugin, quit ChatGPT, choose **Disinstalla plugin ChatGPT…**, confirm and restart ChatGPT. The manager preserves unrelated entries and keeps private rollback copies under `~/Library/Application Support/Planetary Studio/Plugin Backups`.

The app targets Apple silicon and Intel. The ChatGPT connection was tested with Plus on Apple silicon. ChatGPT on Intel, Free and Go remain unverified. Web and mobile clients cannot directly start this local server.

## Build the Universal app

On macOS, use Xcode Command Line Tools, CMake 3.21 or newer and Python 3 for the build. End users need no separate Python installation. The deployment target is macOS 12.

From the repository root run `bash mac-universal-19.1/build.sh`. Move an existing output bundle before rebuilding. The script runs the macos-arm64-release preset with the application target set to arm64 and x86_64. The first build downloads the pinned runtimes, NumPy and Pillow from `runtime.lock.json`, verifies SHA-256 and caches the files under `build/`.

The script packages the connector, icon, skill, installer and both guides under `dist/Planetary Studio.app/Contents/Resources`. Both runtimes are included. Installation copies the runtime components for the active architecture. The build also places both PDFs in `dist/`.

CTest checks both architectures and the ad hoc signature. It exercises installation, direct MCP startup, the 72-tool inventory and removal in a temporary profile. Building does not register a plugin in the developer’s account. The signature is for local use and does not provide notarization.
