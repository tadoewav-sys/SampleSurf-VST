# Third-party dependencies

| Dependency | Pin or source | Distribution terms |
| --- | --- | --- |
| JUCE | 8.0.18 security tag, commit `e929d107f59a7d14d826236bbe66fcc4ee46fdc8` | JUCE 8 commercial terms or AGPLv3. Confirm the applicable license and bundled notices before distributing binaries. |
| VST3 SDK code packaged with JUCE | Version from the pinned JUCE checkout | MIT terms in the SDK's bundled `LICENSE.txt`. Preserve copyright and license notices and observe the VST trademark rules. |
| CEF and Chromium runtime and sandbox bootstrap | Windows x64 158.0.6, Chromium 158.0.8127.89, CEF revision `23f1736` | Optional development helper. CEF is BSD-style and the Chromium distribution includes third-party notices. Review the exact runtime, codecs and signing requirements before shipping. |
| CMake, Ninja, Git and pluginval | Development tooling | Used for builds and verification. |

The optional browser build fetches CEF and copies its license notice to the output directory. The source repository contains no CEF binaries or AI models. Review each optional model and its weights independently before distribution.

- [JUCE license](https://github.com/juce-framework/JUCE/blob/e929d107f59a7d14d826236bbe66fcc4ee46fdc8/LICENSE.md)
- [JUCE licensing](https://juce.com/get-juce/)
- [VST3 SDK license](https://github.com/steinbergmedia/vst3sdk/blob/master/LICENSE.txt)
- [CEF source and license](https://github.com/chromiumembedded/cef/tree/23f1736)
