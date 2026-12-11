# Testing

Run `ctest --preset dev` after a full build. For a dependency-free check, run `cmake --preset core`, `cmake --build --preset core`, then `ctest --preset core`.

| Suite | Coverage |
| --- | --- |
| SampleSurf.Core | Preview silence, stereo ordering, interpolation, loop and stop behavior, mono downmix, concurrent clip replacement, PCM queue wraparound, backpressure and concurrent producer and consumer ordering. |
| SampleSurf.Audio | Generated stereo WAV import, selected-frame preview and export, sample-accurate boundaries, cancellation, source retention, malformed state handling, host audio processing and 32-bit float disk recording, pause, cancellation, overflow and destination conflicts. |

## Verified on Debian 13 x86-64

- GCC 14.2 built the Debug VST3 and standalone. Both CTest suites passed, including with no X11 display.
- pluginval 1.0.4 strictness level 5 passed two runs at 44.1, 48, 88.2, 96 and 192 kHz with 64, 128, 256, 512 and 1024 frame blocks. The check covered cold and warm loads, editor reopening during processing, audio blocks, buses and state.
- The standalone opened a stereo fixture in Xvfb, rendered its waveform, accepted a range and wrote byte-identical 24-bit stereo WAVs through **Export WAV** and **Prepare drag**. The Xvfb drop into a file manager did not complete. Host acceptance and audible output on a physical device remain unverified.

Use the Windows validation script or invoke pluginval directly to repeat host-neutral validation on Windows.

## Continuous integration

The first GitHub Actions run built both Debug formats and passed both CTest suites on Ubuntu 24.04 and Windows Server 2022 x64 with Visual Studio 2022. This verifies the Windows build and automated tests. DAW compatibility remains pending. [Build and test run](https://github.com/tadoewav-sys/SampleSurf-VST/actions/runs/48786824674)

The portable audio suite also passed ten consecutive runs with AddressSanitizer and UndefinedBehaviorSanitizer on Debian 13.

## Browser helper

The Windows x64 browser test launches the CEF sandbox bootstrap, loads two offline pages, reads back the rendered text and shuts down cleanly. Run it with `ctest --preset browser-dev -R SampleSurf.Browser` after building the helper. [First passing Windows run](https://github.com/tadoewav-sys/SampleSurf-VST/actions/runs/48887794744)

## Manual checks pending

- Repeat plugin scan, instantiate, close, reopen and unload on Windows x64 in FL Studio. Test playback on a real output device.
- Try a prepared WAV in FL Studio Playlist, Channel Rack and Sampler. Reopen the DAW project and verify the imported file still resolves. Repeat with Windows display scaling at 100% and 150%.
- Once browser audio capture is wired, serve `tests/Fixtures/stereo-source.html` from loopback. Capture its distinct left and right signals, compare recorded duration and levels, and test helper termination and multiple instances.
- Run a supported VST3 SDK validator, long-recording stress checks, disk-full tests, host clock drift tests, and a Windows installer upgrade on a clean machine before release.
