# Known limitations

- The public browser-to-DAW workflow is incomplete. This build uses local audio imports. The PCM recorder awaits its browser source, and a live waveform has yet to be wired to capture.
- Cloud denied access to `cef-builds.spotifycdn.com` over HTTPS with a CONNECT 403. The network change confirmation did not complete. Windows helper embedding and sandbox verification require a Windows development environment and access to the official CEF SDK.
- Windows standalone and DAW drop compatibility, browser lifecycle, and production installer validation remain open.
- Audition decodes up to 64 MiB per preview clip. Select a shorter range to audition large files. Export streams the selected range from disk at the source rate and supports 24-bit PCM WAV.
- The recorder caps the file at the standard WAV size limit, accepts one source rate per take and publishes to filesystems that support hard links. The planned browser integration needs to handle source-rate transitions and choose a persistent recording path.
- Stem separation and audio-to-MIDI remain future milestones.
