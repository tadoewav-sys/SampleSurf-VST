# Testing

Run `ctest --preset dev` after a full build. For a dependency-free check, run `cmake --preset core`, `cmake --build --preset core`, then `ctest --preset core`.

| Suite | Coverage |
| --- | --- |
| SampleSurf.Core | Preview silence, stereo ordering, interpolation, loop and stop behavior, mono downmix, concurrent clip replacement, PCM queue wraparound, backpressure, concurrent ordering, browser monitor resampling, mono mixing and discontinuity reset. |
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

The Windows browser build also runs `SampleSurf.EmbeddedBrowser` against the helper staged inside the VST3 bundle. Its native Windows test host launches two independent browser panes, checks fixture rendering and resize, then closes and reopens a pane and verifies shutdown. Run both browser tests with `ctest --preset browser-dev -R Browser`. Both Windows formats built and all four suites passed. [Windows embedded-browser verification](https://github.com/tadoewav-sys/SampleSurf-VST/actions/runs/48933519595)

## Browser audio and WAV export

In Windows CI, `SampleSurf.BrowserAudio` plays the two-tone stereo fixture through CEF, checks PCM at the simulated host output and records a 48 kHz stereo float WAV. It verifies both channel frequencies, peak levels and recording length, then trims and verifies a one-second 24-bit stereo WAV. Both Windows formats built and all five tests passed. The Linux core and audio tests passed, including the core monitor checks under AddressSanitizer and UndefinedBehaviorSanitizer. [Windows audio verification](https://github.com/tadoewav-sys/SampleSurf-VST/actions/runs/48937936228)

## Manual checks pending

- Scan and open the browser-enabled bundle in FL Studio on Windows 10 and 11. Open **Browser**, navigate from the address field, test keyboard focus, resize the editor, switch back to **Waveform**, then close and reopen the editor.
- Open two SampleSurf instances in the same FL Studio project. Verify independent browsing, then close one instance while the other is open. Repeat the host tests at 100% and 150% display scaling.
- Try a prepared WAV in FL Studio Playlist, Channel Rack and Sampler. Reopen the DAW project and verify the imported file still resolves. Repeat with Windows display scaling at 100% and 150%.
- In FL Studio, serve `tests/Fixtures/stereo-source.html` from loopback with `py -m http.server 8765 --bind 127.0.0.1 --directory tests/Fixtures`. Open `http://127.0.0.1:8765/stereo-source.html` in SampleSurf. Verify monitoring, recording with the transport stopped, waveform selection and drag into the Playlist. Also check that another application’s audio stays out of the recorded file.
- Run a supported VST3 SDK validator, long-recording stress checks, disk-full tests, host clock drift tests, and a Windows installer upgrade on a clean machine before release.
