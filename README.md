# AegisReverb (VST3)

## Setup

- **CMake** >= 3.25, **C++23** toolchain (**Xcode** / Command Line Tools on macOS).
- **VST3 SDK** next to this repo:

  ```bash
  git clone --recursive https://github.com/steinbergmedia/vst3sdk.git vst3sdk
  ```

  Or set `-DVST3_SDK_ROOT=/path/to/vst3sdk` at configure time.

## Build

```bash
mkdir -p build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build .
```

**Output:** `build/VST3/Release/AegisReverb.vst3` (Debug -> `.../Debug/...`).

## Build and install

Builds with CMake, then symlinks (or copies) the bundle into `~/Library/Audio/Plug-Ins/VST3`:

```bash
./scripts/build-and-install-vst3.sh --build-type Release
```

Options:

```bash
./scripts/build-and-install-vst3.sh --build-type Release
./scripts/build-and-install-vst3.sh --copy
./scripts/build-and-install-vst3.sh --build-dir /path/to/build
```

## Local plugin host

Builds and launches JUCE's `AudioPluginHost` 

```bash
./scripts/run-plugin-host.sh
```