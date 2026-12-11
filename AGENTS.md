# SampleSurf development

- Follow the milestones in ROADMAP.md. Verify the browser-to-DAW sampling workflow before adding optional AI features.
- Keep browser code in a helper process and leave Chromium security protections enabled. Use supported decoded-audio capture and ordinary permitted playback.
- Keep allocations, locks, file I/O, browser calls and inference out of the DAW audio callback. Make buffer limits, producer and consumer ownership, and shutdown behavior explicit.
- Preserve the original recording and use persistent references for exported and project assets.
- Pin dependency versions and record their licensing and redistribution requirements in THIRD_PARTY_NOTICES.md.
- After behavior changes, build the affected targets and run their CTest suites. Record platform verification and outstanding release blockers in TESTING.md and COMPATIBILITY.md.
- Never label a release production-ready without the acceptance checks in ROADMAP.md.
- Commit verified changes and push them to the configured GitHub main branch unless the user directs a different branch. Use fast-forward pushes.
