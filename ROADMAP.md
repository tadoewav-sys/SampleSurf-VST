# Development roadmap

| Milestone | Status and acceptance |
| --- | --- |
| 1 · Foundation | CMake, pinned JUCE, VST3, standalone and automated tests implemented. Linux and Windows x64 build checks passed. [TESTING.md](TESTING.md) records Linux pluginval results and the remaining Windows DAW load and unload checks. |
| 2 · Browser | The Windows browser build embeds the sandboxed CEF helper in a native editor pane. The automated native-host test exercises multiple instances, resize and reopening. Confirm keyboard focus, DPI and lifecycle in FL Studio. |
| 3 · Browser audio | Verify `CefAudioHandler` on the local stereo fixture, validate bounded authenticated IPC, handle clock drift and sample-rate changes, and confirm isolation from unrelated applications. |
| 4 · Sampling MVP | Connect browser PCM to the disk recorder and live waveform. The local-file workflow implements waveform range selection, preview and WAV export. Verify recording with transport stopped and native drop into FL Studio Playlist, Channel Rack and Sampler. |
| 5 · Professional editing | Extend the sample document with undo, zoom, editing, slicing and retrospective capture. Verify edits preserve source recordings. |
| 6 · Musical analysis | Measure tempo, key and transient accuracy against known fixtures. Add confidence, manual corrections and host tempo sync. |
| 7 · Library | Add SQLite, metadata, file organization, search, batch export and recovery checks. |
| 8 · Performance sampler | Add pads, MIDI, bounded voices, routing and project persistence. |
| 9 · Optional AI | Evaluate commercially distributable local models after the sampling MVP passes. Validate transcription and separation, including cancellation and export. |
| 10 · Product polish | Complete accessibility, scaling, settings, diagnostics, error handling and performance profiling. |
| 11 · Production validation | Complete automated and real-host validation, review security and licenses, and test clean installation and upgrades. |
| 12 · Release | Ship signed Windows x64 artifacts, installer, checksums and complete documentation after release gates pass. |

## Release gates

- Build both Windows x64 formats from a clean checkout and repeat loading, unloading and editor reopening in the supported hosts.
- Verify the full browser-to-DAW workflow. Check browser-only audio isolation, monitor and record behavior with the host stopped, capture accuracy, long recordings, waveform edits, native drop and restart-safe exports.
- Exercise multiple instances, recovery after helper termination, failed disk writes and asset restoration. Resolve critical leaks, races and security findings.
- Pass automated tests and VST3 validation. Review all redistributable components, validate installation and upgrades on clean Windows, and document tested DAW compatibility.
- Verify optional models independently or exclude them from the release.
