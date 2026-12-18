#!/usr/bin/env python3
"""Render the bundled game sounds: every SOUNDS entry in games/<game>.py to
sounds/<game>/<name>.wav in the plugin (16-bit mono).

    python3 tools/sfx/make_sounds.py                 all games
    python3 tools/sfx/make_sounds.py tetris pong     just these
    python3 tools/sfx/make_sounds.py --rate 44100    at the synthesizer's own rate

The recipes are synthesized at 44.1 kHz and the files written at 22.05 kHz by
default, which halves their size; the plugin resamples whatever rate a file
has when it loads it. The square and saw waves have harmonics well above
11 kHz, so the rate is lowered with a filtering resampler
(scipy.signal.resample_poly) rather than by dropping samples, which would
alias. Needs numpy, and scipy unless --rate is 44100.

Each sound is normalised to the same peak, so games sound equally loud, and
gets a 5 ms fade at each end so nothing clicks.
"""

import argparse
import importlib.util
import pathlib
import sys
import wave

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from synth import RATE  # noqa: E402

PLUGIN = HERE.parent.parent
PEAK = 0.7   # about -3 dBFS, leaving room when several sounds mix
OUT_RATE = 22050


def render(game, rate=OUT_RATE):
    spec = importlib.util.spec_from_file_location(f"games.{game}", HERE / "games" / f"{game}.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    out = PLUGIN / "sounds" / game
    out.mkdir(parents=True, exist_ok=True)
    wanted = set(mod.SOUNDS)
    for old in out.glob("*.wav"):
        if old.stem not in wanted:
            old.unlink()   # a sound dropped from the recipe
    for name, make in mod.SOUNDS.items():
        x = np.asarray(make(), dtype=float)
        if rate != RATE:
            from scipy.signal import resample_poly
            x = resample_poly(x, rate, RATE)   # low-pass filtered, so nothing aliases
        peak = np.max(np.abs(x)) or 1.0
        x = x / peak * PEAK
        f = min(len(x) // 2, int(rate * 0.005))
        if f:
            x[:f] *= np.linspace(0, 1, f)
            x[-f:] *= np.linspace(1, 0, f)
        pcm = (np.clip(x, -1, 1) * 32767).astype("<i2")
        with wave.open(str(out / f"{name}.wav"), "wb") as w:
            w.setnchannels(1)
            w.setsampwidth(2)
            w.setframerate(rate)
            w.writeframes(pcm.tobytes())
        print(f"{game}/{name}.wav  {len(x) / rate:.2f}s")


def main():
    ap = argparse.ArgumentParser(description="Render the bundled game sounds.")
    ap.add_argument("games", nargs="*", help="games to render (default: all)")
    ap.add_argument("--rate", type=int, default=OUT_RATE,
                    help=f"sample rate of the files written, in Hz (default {OUT_RATE})")
    args = ap.parse_args()
    if args.rate <= 0:
        ap.error("--rate must be positive")
    games = args.games or sorted(p.stem for p in (HERE / "games").glob("*.py") if p.stem != "__init__")
    for g in games:
        if not (HERE / "games" / f"{g}.py").exists():
            ap.error(f"no recipe games/{g}.py")
    for g in games:
        render(g, args.rate)


if __name__ == "__main__":
    main()
