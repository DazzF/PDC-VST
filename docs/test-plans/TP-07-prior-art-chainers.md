# TP-07: Do Metaplugin and PatchWork already align sidechain or song position?

Follows up the [prior-art research](../research/2026-12-16-prior-art-plugin-chainers.md), which could not settle two points from documentation alone. Optional: needs Metaplugin and PatchWork (trial versions are fine; install them yourself).

Method: [method.md](method.md). Needs: Pro-MB, ShaperBox 3, the chainer under test.

## Setup (for each chainer)

- Track **Kick**: `kick_clicks.wav`.
- Track **Bass**: `bass_dc_marked.wav`, the chainer first on the track, sidechain Audio From = Kick.
- Inside the chainer: **Pro-MB** (lookahead on, latency X, set up as in TP-01) → **ShaperBox 3** (duck shape).

## Runs

| Run | Chainer | ShaperBox mode | Routing inside the chainer | Expected if the chainer does **not** compensate |
| --- | --- | --- | --- | --- |
| M1 | Metaplugin | Audio trigger | Metaplugin's sidechain input pin wired straight to ShaperBox's sidechain pin | −X |
| M2 | Metaplugin | Tempo sync | — | −X |
| P1 | PatchWork | Audio trigger | Default (sidechain "distributed dry to all plug-ins") | −X (documented) |
| P2 | PatchWork | Tempo sync | — | −X, unless v2.75's "improved synchronization" shifts it |

Export Bass and measure `--kind duck` for each run.

## What the answers change

- **M1 ≈ 0:** Metaplugin's graph aligns sidechain pins, as JUCE's graph does. Note it in the research as prior art for the sidechain half.
- **M2 or P2 ≈ 0:** that chainer already shifts song position. Check how it handles negative positions (TP-04) and update the research and positioning.
- **All −X:** the research conclusion stands.

## Results

| Date | Live | Chainer + version | Run | X (smp) | Summary line | Notes |
| --- | --- | --- | --- | --- | --- | --- |
| | | | | | | |
