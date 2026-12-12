# Known limitations

- The Windows browser build captures decoded PCM into a 48 kHz stereo WAV and opens the completed take in the waveform editor. A live recording waveform, retrospective recording and configurable capture rates remain open.
- CEF embedding is available in the Windows browser build. Real-host focus and DPI behavior, browser monitoring when FL Studio suspends processing, and FL Studio multi-instance validation remain open. Windows GitHub Actions can download and verify CEF. The Linux Cloud proxy still denies the official download host.
- Windows standalone and DAW drop compatibility, browser lifecycle, and production installer validation remain open.
- Audition decodes up to 64 MiB per preview clip. Select a shorter range to audition large files. Export streams the selected range from disk at the source rate and supports 24-bit PCM WAV.
- The recorder caps the file at the standard WAV size limit, accepts one source rate per take and publishes to filesystems that support hard links. The planned browser integration needs to handle source-rate transitions and choose a persistent recording path.
- Stem separation and audio-to-MIDI remain future milestones.
- Browser takes contain the frames delivered by CEF and use its audio stream clock. CEF starts the stream when the page becomes audible. Gaps with no running audio stream do not add frames to a take.
