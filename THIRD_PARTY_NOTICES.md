# Third-party dependencies

| Dependency | Pin or source | Distribution terms |
| --- | --- | --- |
| JUCE | 8.0.18 security tag, commit `e929d107f59a7d14d826236bbe66fcc4ee46fdc8` | JUCE 8 commercial terms or AGPLv3. Confirm the applicable license and bundled notices before distributing binaries. |
| VST3 SDK code packaged with JUCE | Version from the pinned JUCE checkout | MIT terms in the SDK's bundled `LICENSE.txt`. Preserve copyright and license notices and observe the VST trademark rules. |
| CMake, Ninja, Git and pluginval | Development tooling | Used for builds and verification. |

The project has no bundled CEF runtime or AI models yet. Review CEF's BSD-style project license and the accompanying notices for the exact Chromium binary distribution, including codecs and redistributable components, before packaging a helper. Review each optional model and its weights independently before distribution.

- [JUCE license](https://github.com/juce-framework/JUCE/blob/e929d107f59a7d14d826236bbe66fcc4ee46fdc8/LICENSE.md)
- [JUCE licensing](https://juce.com/get-juce/)
- [VST3 SDK license](https://github.com/steinbergmedia/vst3sdk/blob/master/LICENSE.txt)
