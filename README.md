# Planetary Studio

Private source repository for Elio Donatelli's planetary astrophotography application.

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
