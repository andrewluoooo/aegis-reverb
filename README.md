# AegisReverb (VST3)

## Setup

- **CMake** ≥ 3.25, **C++17** toolchain (**Xcode** / Command Line Tools on macOS).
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

**Output:** `build/VST3/Release/AegisReverb.vst3` (Debug → `…/Debug/…`). A symlink may also appear under `~/Library/Audio/Plug-Ins/VST3`.
