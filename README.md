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

## Helper Scripts

Two helper scripts are available under `scripts/` to speed up local development.

### Install existing build output

Install (symlink by default) an existing `.vst3` bundle into `~/Library/Audio/Plug-Ins/VST3`:

```bash
./scripts/install-vst3.sh
```

Useful options:

```bash
./scripts/install-vst3.sh --copy
./scripts/install-vst3.sh --build-type Release
./scripts/install-vst3.sh --source "/full/path/YourPlugin.vst3"
```

### Build and install in one command

Builds with CMake first, then installs to your user VST3 folder:

```bash
./scripts/build-and-install-vst3.sh
```

Useful options:

```bash
./scripts/build-and-install-vst3.sh --build-type Release
./scripts/build-and-install-vst3.sh --copy
./scripts/build-and-install-vst3.sh --build-dir /path/to/build
```

### Run with Steinberg host (no DAW)

Builds the plugin and Steinberg `editorhost`, then launches `editorhost` with your plugin.
This is useful for fast real-time testing without opening Ableton.

```bash
./scripts/run-steinberg-host.sh
```

Useful options:

```bash
./scripts/run-steinberg-host.sh --build-type Release
./scripts/run-steinberg-host.sh --build-dir /path/to/build
./scripts/run-steinberg-host.sh --name AegisReverb
```

### Standalone QWERTY → VST3 test rig (not part of .vst3)

For fast DSP iteration without opening a DAW or Steinberg host, use the
standalone Python rig at `tools/qwerty_vst3_rig.py`. It turns your computer
keyboard into a polyphonic MIDI controller, generates sawtooth voices in
Python, and routes them through the **real `AegisReverb.vst3` plugin** hosted
in-process via [`pedalboard`](https://github.com/spotify/pedalboard). After
rebuilding the plugin you can just re-run the rig — no DAW rescan required.

Signal flow:

```text
QWERTY keys (pynput, global capture)
  → polyphonic saw oscillator (Python)
  → AegisReverb.vst3 (your real C++ plugin, hosted by pedalboard)
  → sounddevice OutputStream (defaults to MacBook built-in speakers)
```

Install dependencies (one-time):

```bash
python3 -m pip install -r tools/requirements-test-rig.txt
```

Make sure the plugin is built and installed so the rig can find it:

```bash
./scripts/build-and-install-vst3.sh
```

Run:

```bash
python3 tools/qwerty_vst3_rig.py
```

By default the rig loads `~/Library/Audio/Plug-Ins/VST3/AegisReverb.vst3` and
outputs to your MacBook's built-in speakers. Override either with flags:

```bash
python3 tools/qwerty_vst3_rig.py --list-devices
python3 tools/qwerty_vst3_rig.py --device "MacBook"
python3 tools/qwerty_vst3_rig.py --plugin /path/to/AegisReverb.vst3
```

Preset the plugin's parameters from the CLI (values match the plugin's own
ranges: `mix`/`room_size`/`damping` are `0–100`, `pre-delay` is milliseconds,
`gain` is linear):

```bash
python3 tools/qwerty_vst3_rig.py \
    --mix 40 --room-size 75 --damping 35 --pre-delay 20 --gain 1.0
```

Controls while running:

- Notes are **hold-to-sustain**: key down → note on, key up → note off.
- Lower row: `z s x d c v g b h n j m , l . ; /`
- Upper row: `q 2 w 3 e r 5 t 6 y 7 u i`
- `Space` panics (releases all held notes).
- `[` / `]` decrease / increase `mix` by 5.
- `-` / `=` decrease / increase `room_size` by 5.
- `Esc` quits.

Every key event prints a line like
`[input] key='z' note on: C3 (midi=48, 130.81 Hz) active=1` so you can confirm
input is actually reaching the script.

**macOS Accessibility permission:** `pynput` captures keystrokes globally via
the OS Accessibility API, so key input works regardless of which window is
focused (the IDE integrated terminal, for example, will not swallow keys).
On first run macOS will prompt for Accessibility permission for the terminal
app running Python — grant it under
**System Settings → Privacy & Security → Accessibility** and rerun. Because
capture is global, typing anywhere while the rig is running will trigger
notes; press `Esc` to quit before going back to regular typing.
