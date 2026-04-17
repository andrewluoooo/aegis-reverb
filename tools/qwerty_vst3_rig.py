#!/usr/bin/env python3
"""
QWERTY -> Sawtooth synth -> AegisReverb VST3 -> audio output.

This rig exercises the *actual* AegisReverb VST3 plugin (the one this repo
builds) using `pedalboard` as an in-process VST3 host. That way you can hear
changes to the plugin's DSP without opening a full DAW.

Signal flow per audio block:

    QWERTY keys (pynput)
        -> polyphonic saw oscillator (rendered in Python)
        -> pedalboard.VST3Plugin(AegisReverb)  (runs the real C++ plugin code)
        -> sounddevice OutputStream

Install deps:
    pip install -r tools/requirements-test-rig.txt

Typical use:
    # Default: picks MacBook speakers, loads the installed AegisReverb.vst3,
    # uses pynput for global key capture.
    python3 tools/qwerty_vst3_rig.py

    # Custom plugin path + preset values:
    python3 tools/qwerty_vst3_rig.py \
        --plugin ~/Library/Audio/Plug-Ins/VST3/AegisReverb.vst3 \
        --mix 35 --room-size 70 --damping 40 --pre-delay 20 --gain 1.0

While running:
    Lower row: z s x d c v g b h n j m , l . ; /
    Upper row: q 2 w 3 e r 5 t 6 y 7 u i
    SPACE = panic (release all notes)
    [ / ]  = decrease / increase mix
    - / =  = decrease / increase room_size
    ESC   = quit
"""

from __future__ import annotations

import argparse
import os
import sys
import threading
from dataclasses import dataclass
from pathlib import Path

import numpy as np
import sounddevice as sd

try:
    from pedalboard import load_plugin
except Exception as e:  # noqa: BLE001
    print(
        "[fatal] could not import pedalboard. Install with:\n"
        "    pip install -r tools/requirements-test-rig.txt\n"
        f"Import error was: {e!r}",
        file=sys.stderr,
    )
    raise

try:
    from pynput import keyboard as pynput_keyboard
except Exception as e:  # noqa: BLE001
    print(
        "[fatal] could not import pynput. Install with:\n"
        "    pip install -r tools/requirements-test-rig.txt\n"
        f"Import error was: {e!r}",
        file=sys.stderr,
    )
    raise


# ---------------------------------------------------------------------------
# Synth / rig constants
# ---------------------------------------------------------------------------

SAMPLE_RATE = 48_000
BLOCK_SIZE = 256
MAX_VOICES = 8
MASTER_GAIN = 0.18  # keep saw headroom sane before the plugin

DEFAULT_PLUGIN_PATH = Path.home() / "Library/Audio/Plug-Ins/VST3/AegisReverb.vst3"

NOTE_NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]

# White-key-ish row + accidentals on top row. 'a'/'f'/'k' are deliberately
# unmapped because they fall between adjacent white keys on a piano.
KEY_TO_MIDI: dict[str, int] = {
    "z": 48, "s": 49, "x": 50, "d": 51, "c": 52, "v": 53, "g": 54, "b": 55,
    "h": 56, "n": 57, "j": 58, "m": 59, ",": 60, "l": 61, ".": 62, ";": 63,
    "/": 64,
    "q": 60, "2": 61, "w": 62, "3": 63, "e": 64, "r": 65, "5": 66, "t": 67,
    "6": 68, "y": 69, "7": 70, "u": 71, "i": 72,
}


def midi_note_name(note: int) -> str:
    return f"{NOTE_NAMES[note % 12]}{note // 12 - 1}"


# ---------------------------------------------------------------------------
# Voice / synth
# ---------------------------------------------------------------------------

@dataclass
class Voice:
    active: bool = False
    midi_note: int = -1
    velocity: float = 0.0
    phase: float = 0.0
    phase_inc: float = 0.0


class SawSynth:
    """Naive polyphonic saw oscillator. No anti-aliasing - this is a test rig.
    The point is to generate a steady signal to feed into the plugin under test,
    not to sound pretty on its own.
    """

    def __init__(self, sample_rate: int, max_voices: int = MAX_VOICES) -> None:
        self.sample_rate = sample_rate
        self.voices = [Voice() for _ in range(max_voices)]
        self.lock = threading.Lock()
        self.active_notes: set[int] = set()

    @staticmethod
    def midi_to_freq(note: int) -> float:
        return 440.0 * (2.0 ** ((note - 69) / 12.0))

    def note_on(self, note: int, velocity: float = 0.9) -> bool:
        with self.lock:
            if note in self.active_notes:
                return False
            slot: Voice | None = None
            for v in self.voices:
                if not v.active:
                    slot = v
                    break
            if slot is None:
                slot = self.voices[0]
            slot.active = True
            slot.midi_note = note
            slot.velocity = velocity
            slot.phase = 0.0
            slot.phase_inc = self.midi_to_freq(note) / self.sample_rate
            self.active_notes.add(note)
            return True

    def note_off(self, note: int) -> bool:
        with self.lock:
            if note not in self.active_notes:
                return False
            for v in self.voices:
                if v.active and v.midi_note == note:
                    v.active = False
                    v.midi_note = -1
                    v.velocity = 0.0
            self.active_notes.discard(note)
            return True

    def panic(self) -> int:
        with self.lock:
            n = len(self.active_notes)
            for v in self.voices:
                v.active = False
                v.midi_note = -1
                v.velocity = 0.0
            self.active_notes.clear()
            return n

    def render_block(self, frames: int) -> np.ndarray:
        """Render a mono block as float32, shape (frames,)."""
        out = np.zeros(frames, dtype=np.float32)
        with self.lock:
            actives = [v for v in self.voices if v.active]
            if not actives:
                return out
            n = len(actives)
            for v in actives:
                # Vectorized saw generation for this voice.
                phases = v.phase + v.phase_inc * np.arange(frames, dtype=np.float32)
                phases = np.mod(phases, 1.0)
                out += (2.0 * phases - 1.0).astype(np.float32) * v.velocity
                v.phase = float((v.phase + v.phase_inc * frames) % 1.0)
            out *= MASTER_GAIN / float(n)
        return out


# ---------------------------------------------------------------------------
# Plugin host wrapper
# ---------------------------------------------------------------------------

class PluginHost:
    """Thin wrapper around a pedalboard VST3Plugin for stateful, block-by-block
    processing."""

    def __init__(self, plugin_path: Path, sample_rate: int) -> None:
        if not plugin_path.exists():
            raise FileNotFoundError(
                f"Plugin not found at {plugin_path}. Build/install the VST3 "
                f"first (see scripts/build-and-install-vst3.sh)."
            )
        print(f"[plugin] loading {plugin_path}")
        self.plugin = load_plugin(str(plugin_path))
        self.sample_rate = sample_rate
        self.param_lock = threading.Lock()
        self.available_params = list(self.plugin.parameters.keys())
        print(f"[plugin] loaded '{self.plugin.name}' with params: "
              f"{', '.join(self.available_params)}")

    def set_param(self, name: str, value: float) -> float | None:
        if name not in self.available_params:
            print(f"[plugin] no such parameter: {name}", flush=True)
            return None
        with self.param_lock:
            setattr(self.plugin, name, value)
            new_val = getattr(self.plugin, name)
        print(f"[plugin] {name} = {new_val}", flush=True)
        return new_val

    def get_param(self, name: str) -> float | None:
        if name not in self.available_params:
            return None
        with self.param_lock:
            return getattr(self.plugin, name)

    def nudge(self, name: str, delta: float, lo: float, hi: float) -> None:
        cur = self.get_param(name)
        if cur is None:
            return
        new = max(lo, min(hi, float(cur) + delta))
        self.set_param(name, new)

    def process(self, stereo_block: np.ndarray) -> np.ndarray:
        """Process a (2, frames) float32 stereo block through the plugin.
        Returns the processed stereo block with the same shape."""
        with self.param_lock:
            out = self.plugin.process(
                stereo_block,
                self.sample_rate,
                buffer_size=stereo_block.shape[1],
                reset=False,
            )
        return np.asarray(out, dtype=np.float32)


# ---------------------------------------------------------------------------
# Rig
# ---------------------------------------------------------------------------

class Rig:
    def __init__(
        self,
        plugin_path: Path,
        output_device: int | None,
        initial_params: dict[str, float],
    ) -> None:
        self.synth = SawSynth(SAMPLE_RATE)
        self.host = PluginHost(plugin_path, SAMPLE_RATE)
        self.output_device = output_device
        self._stop_event = threading.Event()

        for name, value in initial_params.items():
            if value is not None:
                self.host.set_param(name, value)

    # ----- audio -----

    def audio_callback(self, outdata: np.ndarray, frames: int, _time, status) -> None:
        if status:
            # Printing from the audio thread is OK here because this is a test
            # tool; dropouts are informative rather than catastrophic.
            print(f"[audio] {status}", flush=True)

        mono = self.synth.render_block(frames)
        stereo = np.stack([mono, mono], axis=0)  # shape (2, frames)

        try:
            processed = self.host.process(stereo)
        except Exception as e:  # noqa: BLE001
            print(f"[audio] plugin process error: {e!r}", flush=True)
            processed = stereo

        # Pedalboard may return either (channels, frames) or (frames, channels).
        if processed.ndim == 2 and processed.shape[0] == 2 and processed.shape[1] == frames:
            outdata[:, 0] = processed[0]
            outdata[:, 1] = processed[1]
        elif processed.ndim == 2 and processed.shape[0] == frames and processed.shape[1] == 2:
            outdata[:] = processed
        elif processed.ndim == 1 and processed.shape[0] == frames:
            outdata[:, 0] = processed
            outdata[:, 1] = processed
        else:
            # Unexpected shape - zero out so we don't blast garbage.
            outdata.fill(0.0)
            print(f"[audio] unexpected plugin output shape: {processed.shape}", flush=True)

    # ----- input -----

    def _log(self, key_label: str, note: int, action: str) -> None:
        freq = SawSynth.midi_to_freq(note)
        with self.synth.lock:
            n_active = len(self.synth.active_notes)
        print(
            f"[input] key={key_label!r} note {action}: {midi_note_name(note)} "
            f"(midi={note}, {freq:.2f} Hz) active={n_active}",
            flush=True,
        )

    def _on_press(self, key) -> bool | None:
        if key == pynput_keyboard.Key.esc:
            print("[input] ESC -> quitting", flush=True)
            self._stop_event.set()
            return False
        if key == pynput_keyboard.Key.space:
            n = self.synth.panic()
            print(f"[input] SPACE -> panic, cleared {n} note(s)", flush=True)
            return None

        if not isinstance(key, pynput_keyboard.KeyCode):
            return None
        ch = (key.char or "").lower()
        if not ch:
            return None

        # Parameter nudges. Kept small so you can audibly sweep.
        if ch == "[":
            self.host.nudge("mix", -5.0, 0.0, 100.0)
            return None
        if ch == "]":
            self.host.nudge("mix", +5.0, 0.0, 100.0)
            return None
        if ch == "-":
            self.host.nudge("room_size", -5.0, 0.0, 100.0)
            return None
        if ch == "=":
            self.host.nudge("room_size", +5.0, 0.0, 100.0)
            return None

        if ch in KEY_TO_MIDI:
            note = KEY_TO_MIDI[ch]
            if self.synth.note_on(note):
                self._log(ch, note, "on")
        else:
            print(f"[input] unmapped key: {ch!r}", flush=True)
        return None

    def _on_release(self, key) -> None:
        if not isinstance(key, pynput_keyboard.KeyCode):
            return
        ch = (key.char or "").lower()
        if not ch or ch not in KEY_TO_MIDI:
            return
        note = KEY_TO_MIDI[ch]
        if self.synth.note_off(note):
            self._log(ch, note, "off")

    # ----- main loop -----

    def run(self) -> None:
        self._print_banner()
        with sd.OutputStream(
            samplerate=SAMPLE_RATE,
            blocksize=BLOCK_SIZE,
            channels=2,
            dtype="float32",
            callback=self.audio_callback,
            device=self.output_device,
        ):
            with pynput_keyboard.Listener(
                on_press=self._on_press,
                on_release=self._on_release,
            ) as listener:
                try:
                    while not self._stop_event.is_set() and listener.running:
                        self._stop_event.wait(timeout=0.1)
                except KeyboardInterrupt:
                    self._stop_event.set()
                finally:
                    listener.stop()

    def _print_banner(self) -> None:
        print("QWERTY -> Saw -> AegisReverb VST3 test rig")
        print("Lower row: z s x d c v g b h n j m , l . ; /")
        print("Upper row: q 2 w 3 e r 5 t 6 y 7 u i")
        print("SPACE=panic  ESC=quit   [ / ]=mix -/+   - / ==room_size -/+")
        print(
            "[rig] Keys captured GLOBALLY via Accessibility API. "
            "On macOS you may need to grant Accessibility permission to the "
            "terminal app running Python "
            "(System Settings -> Privacy & Security -> Accessibility)."
        )


# ---------------------------------------------------------------------------
# Device selection
# ---------------------------------------------------------------------------

def choose_output_device(preferred_name: str | None) -> int:
    devices = sd.query_devices()
    outputs = [
        (idx, d["name"])
        for idx, d in enumerate(devices)
        if d.get("max_output_channels", 0) > 0
    ]
    if not outputs:
        raise RuntimeError("No output devices found.")

    if preferred_name:
        target = preferred_name.lower()
        for idx, name in outputs:
            if target in name.lower():
                return idx
        raise RuntimeError(f"No output device matched '{preferred_name}'.")

    # Prefer the Mac's built-in speakers so we don't grab an AirPlay/BT sink.
    builtin_keywords = ("macbook", "built-in", "built in", "internal speakers")
    for idx, name in outputs:
        if any(k in name.lower() for k in builtin_keywords):
            return idx
    for idx, name in outputs:
        if "speaker" in name.lower():
            return idx
    return outputs[0][0]


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------

def main() -> int:
    parser = argparse.ArgumentParser(
        description="QWERTY -> saw -> AegisReverb VST3 test rig",
    )
    parser.add_argument(
        "--plugin",
        type=Path,
        default=DEFAULT_PLUGIN_PATH,
        help=f"Path to the AegisReverb.vst3 bundle (default: {DEFAULT_PLUGIN_PATH})",
    )
    parser.add_argument(
        "--device",
        type=str,
        default=None,
        help="Output device name substring (e.g. 'MacBook', 'AirPods'). "
             "If omitted, prefers the MacBook's built-in speakers.",
    )
    parser.add_argument("--list-devices", action="store_true",
                        help="List output devices and exit.")
    parser.add_argument("--mix", type=float, default=None,
                        help="Initial mix value (0-100).")
    parser.add_argument("--room-size", type=float, default=None,
                        help="Initial room_size value (0-100).")
    parser.add_argument("--damping", type=float, default=None,
                        help="Initial damping value (0-100).")
    parser.add_argument("--pre-delay", type=float, default=None,
                        help="Initial pre_delay_ms value.")
    parser.add_argument("--gain", type=float, default=None,
                        help="Initial output gain.")
    args = parser.parse_args()

    if args.list_devices:
        for idx, d in enumerate(sd.query_devices()):
            if d.get("max_output_channels", 0) > 0:
                print(f"{idx}: {d['name']}")
        return 0

    device_idx = choose_output_device(args.device)
    print(f"Using output device [{device_idx}]: "
          f"{sd.query_devices(device_idx)['name']}")

    initial_params = {
        "mix": args.mix,
        "room_size": args.room_size,
        "damping": args.damping,
        "pre_delay_ms": args.pre_delay,
        "gain": args.gain,
    }

    # Resolve ~/ and relative paths for the plugin.
    plugin_path = Path(os.path.expanduser(str(args.plugin))).resolve()

    rig = Rig(
        plugin_path=plugin_path,
        output_device=device_idx,
        initial_params=initial_params,
    )
    rig.run()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
