# Planetary Studio

Source repository for Elio Donatelli's planetary astrophotography application.

## Mac Universal 19.6.1 · Installer02

[Manuale italiano (PDF)](mac-universal-19.1/manual/Planetary_Studio_19.6.1_IT.pdf) · [English guide (PDF)](mac-universal-19.1/manual/Planetary_Studio_19.6.1_EN.pdf)

This edition bundles the optional Planetary Studio MCP plugin, workflow skill and private runtime. Use **MCP Folders** to install, update or remove the plugin. [ChatGPT Desktop for macOS](https://chatgpt.com/download/) is a separate application. The guides cover setup and verification on pages 3–6.

[Build instructions and compatibility](mac-universal-19.1/README.md) · Run `bash mac-universal-19.1/build.sh` from the repository root. The Mac branch and source folder retain their historical 19.1 names.

## Historical baseline

macOS release build 9 (22 December 2026), locally approved and installed. It
includes SER/video processing, stack quality and selection, Gaussian Fine/Medium/Coarse
wavelets, the original on-device AI deconvolution and denoise, adjustable color
references, processing presets, project save/reopen, and native-resolution image export.

## Build the historical baseline on macOS

Install Xcode Command Line Tools. The native UI uses Objective-C++/AppKit;
the processing code is C++20 with Accelerate and other macOS frameworks.

    bash release_rc_build9/build.sh

The app is built in the release directory; it is not installed automatically.
The CMake project at the root builds the portable SER reader and its tests.

The build embeds the approved preset library (including small preview thumbnails)
and the existing trained inference weights; original captures, training data,
experimental builds, archives and binaries are deliberately not included.
Windows and other platforms have not been ported or validated in this repository.
