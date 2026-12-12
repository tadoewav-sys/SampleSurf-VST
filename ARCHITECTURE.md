# Architecture

## Current implementation

- `source/Plugin` owns the JUCE entry point, output bus and versioned project state. The state stores the local source path, frame range and loop flag.
- `source/Editor` handles disk-backed sample references and frame ranges. The editor and WAV writer read bounded blocks. Preview may allocate up to 64 MiB per loaded clip.
- `source/UI` uses JUCE's cached audio thumbnails for waveform rendering. A background worker reads source files and writes exports. GUI state and sample selection stay on the message thread.
- `source/Audio` provides the stereo frame type, a bounded single-producer/single-consumer ring and an audition engine. One control thread publishes immutable preview clips to the single audio callback. A hazard pointer keeps a clip alive for the current block, and the control thread reclaims it. The callback uses linear interpolation for audition and handles host rate changes on block boundaries.
- `source/Recording` accepts stereo PCM at a fixed rate for each take. The caller serializes control and PCM on one capture thread. A separate worker drains the bounded queue into a temporary 32-bit float WAV. The final file becomes visible after verification. Recording, pause, finalize and cancellation are independent of the host transport. Queue overflow fails the take explicitly.
- `source/Export` writes source-rate 24-bit PCM WAV from a frame selection and checks the completed header before moving the temporary file into place. Drag preparation uses a unique persistent path.

## Browser helper

The optional Windows x64 CEF target uses CEF's bundled bootstrap executable to load a client DLL in a separate process with sandbox information. It hosts Chromium and its native navigation controls, uses an in-memory browsing profile and allocates a unique temporary CEF root per session. It can also open its own window for development.

## Browser integration design

The Windows editor starts the helper on first use of **Browser**. The helper creates a native child window under the editor and keeps its bounds synchronized with the editor. The host inherits exactly two events into that child process for readiness and shutdown. Browser startup never requires loading CEF into the DAW. A helper-side watchdog bounds shutdown after the host closes or exits, without waiting for Chromium from the audio callback. The plugin and standalone each find the helper in their own build artifacts.

Use separate, versioned IPC channels for control and PCM. Validate limits and message order before processing control messages. Limit channel access to the current user and authenticate each helper session. Keep file handles and native privileged operations out of the renderer.

Carry sample rate, channel layout, timestamps and sequence information with PCM. Bridge the browser clock to the host clock using buffering and resampling. Route recording from the independently paced capture source so suspending the DAW stops monitoring without stopping the take. Validate discontinuities, rate changes, simultaneous tabs and helper shutdown against the deterministic fixture.
