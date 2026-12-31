# Planetary Studio

Source repository for Elio Donatelli's planetary astrophotography application.

## Download / Downloads

**Choose only your operating system / Scegli soltanto il tuo sistema operativo:**

- **[Mac Universal – 19.6.1 Batch01 (Intel + Apple Silicon)](https://github.com/eliodonatelli-wq/Planetary-Studio/releases/download/mac-universal-19.6.1-batch01/Planetary-Studio-Mac-Universal-19.6.1-Batch01.zip)**
- **[Windows x64 – 19.6.1 RC1](https://github.com/eliodonatelli-wq/Planetary-Studio/releases/download/windows-19.6.1-rc1/Planetary-Studio-Windows-x64-19.6.1-rc1.zip)**

**Manuali / Guides:** [Italiano](https://github.com/eliodonatelli-wq/Planetary-Studio/releases/download/mac-universal-19.6.1-batch01/Planetary_Studio_19.6.1_IT.pdf) · [English](https://github.com/eliodonatelli-wq/Planetary-Studio/releases/download/mac-universal-19.6.1-batch01/Planetary_Studio_19.6.1_EN.pdf)

**Filmato di prova SER / Jupiter sample SER:** [Mac](https://github.com/eliodonatelli-wq/Planetary-Studio/releases/download/mac-universal-19.6.1-batch01/Jupiter-Test-ASI224MC-3749-frames.ser) · [Windows](https://github.com/eliodonatelli-wq/Planetary-Studio/releases/download/windows-19.6.1-rc1/Jupiter-Test-ASI224MC-3749-frames.ser) – 3,749 frames, 1.04 GB, both platforms.

Test builds / Versioni di collaudo: Mac Batch01 is ad hoc signed, not notarized; Windows RC1 is unsigned and awaits physical PC validation. The new Batch01 MCP changes are Mac-only for now. See [release notes](https://github.com/eliodonatelli-wq/Planetary-Studio/releases) for details. The source baseline below describes the historical main branch, not the current downloads.

## Baseline

macOS release build 9 (22 December 2026), locally approved and installed. It
includes SER/video processing, stack quality and selection, Gaussian Fine/Medium/Coarse
wavelets, the original on-device AI deconvolution and denoise, adjustable color
references, processing presets, project save/reopen, and native-resolution image export.

## Build on macOS

Install Xcode Command Line Tools. The native UI uses Objective-C++/AppKit;
the processing code is C++20 with Accelerate and other macOS frameworks.

    bash release_rc_build9/build.sh

The app is built in the release directory; it is not installed automatically.
The CMake project at the root builds the portable SER reader and its tests.

The build embeds the approved preset library (including small preview thumbnails)
and the existing trained inference weights; original captures, training data,
experimental builds, archives and binaries are deliberately not included.
Windows and other platforms have not been ported or validated in this repository.
