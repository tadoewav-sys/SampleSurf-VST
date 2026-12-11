# Build instructions

## Windows x64

Install Visual Studio 2022 Build Tools with **Desktop development with C++** and a Windows SDK. Install Git, CMake 3.28+ and Ninja. From an **x64 Developer PowerShell** at the repository root:

```powershell
./scripts/setup.ps1
./scripts/configure.ps1 -Preset dev
./scripts/build.ps1 -Preset dev
./scripts/test.ps1 -Preset dev
```

Use `release` or `relwithdebinfo` in place of `dev` for the corresponding configuration. Run `./scripts/validate.ps1 -PluginVal C:/tools/pluginval.exe -Preset dev` with a local pluginval installation.

### Correcting a 32-bit CMake configuration

The Ninja presets request x64 when opened in Visual Studio. At the command line, Ninja uses the compiler from the active PowerShell environment. If CMake reports a 32-bit target, open an x64 Developer PowerShell and reconfigure with `cmake --preset dev --fresh` or `cmake --preset browser-dev --fresh`. The `--fresh` flag clears the preset's cached compiler selection.

## Linux x64 development

On Debian or Ubuntu, install `g++ git cmake ninja-build pkg-config libasound2-dev libfreetype-dev libfontconfig1-dev libx11-dev libxext-dev libxinerama-dev libxrandr-dev libxcursor-dev`. Use a CMake version that meets the minimum above. Run:

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
```

Both platforms download a JUCE source archive pinned by commit and SHA-256 in CMakeLists.txt. For an offline configuration, pass `-DFETCHCONTENT_SOURCE_DIR_JUCE=/path/to/pinned/JUCE` and verify the checkout matches that commit.

The build produces `SampleSurf.vst3` in the `VST3` artifact directory and the standalone executable in `Standalone`. Keep the full directory structure when moving the VST3 bundle. Use the `core` preset for the JUCE-free C++ audio tests.

## Windows browser helper

The **Debug with CEF browser helper** preset adds a separate development executable. It downloads the pinned Windows x64 CEF SDK from the official CEF CDN. Use the same x64 Visual Studio Developer PowerShell as the standard build.

```powershell
cmake --preset browser-dev
cmake --build --preset browser-dev --target SampleSurfBrowser
ctest --preset browser-dev -R SampleSurf.Browser
& ".\build\browser-dev\browser\Debug\SampleSurfBrowser.exe"
```

Keep the helper DLL, CEF runtime and resources beside the executable. The normal `dev` preset builds the VST3 and standalone audio editor without downloading CEF.
