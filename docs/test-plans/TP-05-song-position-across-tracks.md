# TP-05: Live reports the same song position on every track, whatever each track's compensation delay

Answers open question 6. The v2 Sender stamps each block with the song position it receives, and the host matches blocks by stamp. If Live gives tracks with different compensation delays different positions for the same audio, the stamps differ by that delay and calibration must correct it.

Method: [method.md](method.md). Needs: ShaperBox 3 (as a position probe), Pro-MB.

## How it measures position

A tempo-synced ShaperBox placed **first** on a track ducks wherever the song position it receives says a beat is. If two tracks receive the same position for the same audio, both ducks land on the grid in the export.

## Setup

- Track **A**: `bass_dc.wav`, ShaperBox 3 first (tempo sync, duck shape). No other devices.
- Track **B**: `bass_dc.wav`, ShaperBox 3 first (same settings), then **Pro-MB** with lookahead on (latency X) **after** it.
- Track B now has more latency than A, so Live delays A (and the rest of the set) by X to compensate.

## Runs

| Run | Change | What it shows |
| --- | --- | --- |
| 1 | As set up | Does A's ShaperBox still duck on the grid when A is being delayed? |
| 2 | Move Pro-MB on B to a **return** track that B sends to | Compensation through returns |
| 3 | Add a second latent device on B (larger total) | Scales with the delay? |
| 4 | As 1, recorded in real time (resample) instead of exported | Real time vs offline render |

Export A and B for each run and measure both with `--kind duck`.

## Pass criteria

Live reports consistent positions if A and B have the same mean offset (±1 sample) in every run. If A's offset changes by X when B gains latency, positions are not consistent, and the Sender's calibration (or a per-track position correction) is required in v2.

## Results

| Date | Live | Buffer | Run | X (smp) | A summary | B summary | Notes |
| --- | --- | --- | --- | --- | --- | --- | --- |
| | | | | | | | |
