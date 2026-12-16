"""Generates the test signals used by the Live test plans (docs/test-plans/).

Every file starts exactly on bar 1 and is a whole number of bars long, so it can be dropped
into Live at 1.1.1 with warping off. Defaults: 48 kHz, 124 BPM, 4/4, 8 bars.

    kick_clicks.wav   one single-sample click (1.0) on every beat; stands in for the kick
    bass_dc.wav       constant 0.5 (DC); a duck shows up as a sharp step down
    bass_dc_marked.wav  the same, with a one-sample spike to 1.0 on every beat, so the grid can
                      be read from the processed audio itself
    grid_click_bar.wav  one click at the start of every bar only (for song-position tests)

Usage:
    python -I tools/make_test_signals.py --out signals [--rate 48000] [--bpm 124] [--bars 8]

Set Live's sample rate to the same --rate before importing.
"""

import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from wavio import write_wav  # noqa: E402

DC_LEVEL = 0.5


def beat_positions(rate, bpm, bars, beats_per_bar=4):
    """Sample positions of every beat, rounded to the nearest sample."""
    samples_per_beat = rate * 60.0 / bpm
    return [int(round(b * samples_per_beat)) for b in range(bars * beats_per_bar)]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--out", required=True, help="output folder")
    parser.add_argument("--rate", type=int, default=48000)
    parser.add_argument("--bpm", type=float, default=124.0)
    parser.add_argument("--bars", type=int, default=8)
    args = parser.parse_args()

    os.makedirs(args.out, exist_ok=True)

    length = int(round(args.bars * 4 * args.rate * 60.0 / args.bpm))
    beats = beat_positions(args.rate, args.bpm, args.bars)

    kick = [0.0] * length
    for p in beats:
        kick[p] = 1.0

    dc = [DC_LEVEL] * length

    marked = list(dc)
    for p in beats:
        marked[p] = 1.0

    bars_only = [0.0] * length
    for p in beats[::4]:
        bars_only[p] = 1.0

    stereo = lambda x: [x, list(x)]  # noqa: E731
    files = {
        "kick_clicks.wav": kick,
        "bass_dc.wav": dc,
        "bass_dc_marked.wav": marked,
        "grid_click_bar.wav": bars_only,
    }

    for name, signal in files.items():
        write_wav(os.path.join(args.out, name), args.rate, stereo(signal))

    print(f"Wrote {len(files)} files to {args.out}: {args.rate} Hz, {args.bpm} BPM, {args.bars} bars, "
          f"{args.rate * 60.0 / args.bpm:.3f} samples per beat")


if __name__ == "__main__":
    main()
