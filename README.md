# SampleSurf

SampleSurf is a C++20 and JUCE 8 sampling workstation in development for Windows x64. The intended workflow captures permitted audio from an isolated Chromium browser, edits it, and drops persistent sample files into a DAW. FL Studio is the first target host.

The current development build opens local mono and stereo audio files, draws a cached waveform, previews selected frames with optional looping, and exports 24-bit PCM WAV. The VST3 remembers the source path, selection and loop setting in the host project. **Prepare drag** renders a persistent file for native dragging. The recording writer is tested against generated PCM and still needs a browser source.

The optional Windows browser build embeds a sandboxed, out-of-process Chromium helper in the editor. See [BUILD.md](BUILD.md#windows-browser-build) for the browser preset. It can monitor browser audio and record a take directly into the waveform editor. See [USER_GUIDE.md](USER_GUIDE.md#record-browser-audio-on-windows) for the recording workflow.

## Build

Use CMake 3.28 or newer, Ninja, Git and a C++20 compiler. On Windows, run from an x64 Visual Studio Developer PowerShell. [BUILD.md](BUILD.md) lists Linux packages and Windows build scripts.

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
```

Find the standalone application and VST3 under `build/dev/SampleSurf_artefacts/Debug`. Use the `core` preset to run portable audio tests without downloading JUCE.

See the [user guide](USER_GUIDE.md) for the local sample workflow, [roadmap](ROADMAP.md) for browser milestones and [compatibility](COMPATIBILITY.md) for what has been verified. Development builds are for evaluation. Review the [third-party terms](THIRD_PARTY_NOTICES.md) before distributing binaries.
