# Security

Audio import and export run outside the real-time callback. Project state uses versioned XML inside the JUCE state envelope, limits the serialized input size and stores path references to local assets. Drag export files remain in the export directory for sessions that reference them. Share project files and logs with care because they may include filesystem paths.

The browser design requires a separate sandboxed CEF helper, normal Chromium certificate validation and session-scoped IPC. Before shipping browser integration, verify sandbox startup fails closed, input validation covers all IPC message types, untrusted pages have no arbitrary native bindings, and downloads and permissions use explicit user decisions. Use supported decoded PCM capture through ordinary permitted playback.

Report a vulnerability privately to the maintainer through GitHub if private vulnerability reporting is enabled. Avoid attaching recordings, cookies, credentials or project data that the maintainer does not need.
