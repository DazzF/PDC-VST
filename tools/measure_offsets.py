"""Measures how far events in an exported WAV land from the beat grid, in samples.

Export from Live starting at 1.1.1 so sample 0 of the file is bar 1, beat 1. Then, per beat,
this finds the event of the chosen kind nearest to that beat and reports its offset.
A negative offset means the event is early (the problem this project fixes).

Event kinds:
    click   a single-sample spike: the first sample whose absolute value crosses --threshold
            (default 0.75) after being below it
    duck    the start of a volume duck on a steady signal: the first sample that falls below
            --threshold (default 0.75) of the level measured just before it. A duck in the first
            64 samples of the file cannot be measured, so beat 1.1 usually shows as "-".

Usage:
    python -I tools/measure_offsets.py export.wav --bpm 124 --kind duck [--channel 0]
                                       [--window-ms 40] [--threshold 0.75] [--csv out.csv]

Prints one line per beat and a summary: mean, min and max offset, and how many beats are
within +/-1 sample. Exits 1 if no events were found.
"""

import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from wavio import read_wav  # noqa: E402

LEVEL_LOOKBACK = 64  # samples averaged to find the level before a duck


def find_clicks(x, threshold):
    events, above = [], False
    for i, v in enumerate(x):
        a = abs(v)
        if a >= threshold and not above:
            events.append(i)
        above = a >= threshold
    return events


def find_ducks(x, threshold):
    """Indices where |x| drops below threshold x the recent steady level."""
    events = []
    i = LEVEL_LOOKBACK
    n = len(x)
    while i < n:
        window = x[i - LEVEL_LOOKBACK:i]
        level = sum(abs(v) for v in window) / LEVEL_LOOKBACK
        a = abs(x[i])
        if level > 1e-4:
            # A real falling edge: the previous sample was still above the threshold.
            if a < level * threshold and abs(x[i - 1]) >= level * threshold:
                events.append(i)
                i += LEVEL_LOOKBACK  # skip the rest of this duck's edge
                continue
        i += 1
    return events


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("wav")
    parser.add_argument("--bpm", type=float, required=True)
    parser.add_argument("--kind", choices=["click", "duck"], default="duck")
    parser.add_argument("--channel", type=int, default=0)
    parser.add_argument("--threshold", type=float, default=0.75)
    parser.add_argument("--window-ms", type=float, default=40.0,
                        help="only events within this distance of a beat count")
    parser.add_argument("--every", type=int, default=1,
                        help="measure every Nth beat (4 = once per bar)")
    parser.add_argument("--csv", help="also write beat,expected,found,offset rows here")
    args = parser.parse_args()

    rate, channels = read_wav(args.wav)
    x = channels[args.channel]

    if args.kind == "click":
        events = find_clicks(x, args.threshold)
    else:
        events = find_ducks(x, args.threshold)

    samples_per_beat = rate * 60.0 / args.bpm
    window = rate * args.window_ms / 1000.0
    n_beats = int(len(x) / samples_per_beat)

    rows = []
    for beat in range(0, n_beats, args.every):
        expected = beat * samples_per_beat
        near = [e for e in events if abs(e - expected) <= window]
        if not near:
            rows.append((beat, round(expected), None, None))
            continue
        found = min(near, key=lambda e: abs(e - expected))
        rows.append((beat, round(expected), found, found - round(expected)))

    print(f"{os.path.basename(args.wav)}: {rate} Hz, {args.bpm} BPM, kind={args.kind}, "
          f"channel {args.channel}, {len(events)} events found")
    print(f"{'beat':>5} {'bar.beat':>9} {'expected':>10} {'found':>10} {'offset smp':>11} {'offset ms':>10}")

    for beat, expected, found, offset in rows:
        barbeat = f"{beat // 4 + 1}.{beat % 4 + 1}"
        if found is None:
            print(f"{beat:>5} {barbeat:>9} {expected:>10} {'-':>10} {'-':>11} {'-':>10}")
        else:
            print(f"{beat:>5} {barbeat:>9} {expected:>10} {found:>10} {offset:>11} {1000.0 * offset / rate:>10.3f}")

    offsets = [r[3] for r in rows if r[3] is not None]

    if args.csv:
        with open(args.csv, "w", encoding="utf-8") as f:
            f.write("beat,expected,found,offset\n")
            for beat, expected, found, offset in rows:
                f.write(f"{beat},{expected},{'' if found is None else found},{'' if offset is None else offset}\n")

    if not offsets:
        print("No events near the grid. Check --kind, --channel, --threshold and that the export starts at 1.1.1.")
        sys.exit(1)

    within = sum(1 for o in offsets if abs(o) <= 1)
    mean = sum(offsets) / len(offsets)
    print(f"\nmeasured {len(offsets)}/{len(rows)} beats: mean {mean:+.2f} smp ({1000 * mean / rate:+.3f} ms), "
          f"min {min(offsets):+d}, max {max(offsets):+d}, within +/-1 sample: {within}/{len(offsets)}")


if __name__ == "__main__":
    main()
