# TP-04: How ShaperBox 3 and Pro-MB handle a shifted song position, including negative positions

> **Complete, pass.** The tempo-sync fault is fixed through PDC Host in export, real time, mid-bar starts, loops and 1-bar cycles; negative and wrapped positions are fine. [Conclusion](runs/TP-04-2026-12-17.md#tp-04-conclusion).

Answers open question 3. PDC Host gives a plugin after latent ones a song position moved back by the latency ahead of it. At the start of playback that position is negative, and at a loop restart it wraps to the end of the loop. Plugins may treat these cases differently.

Method: [method.md](method.md). Needs: PDC Host build (see TP-03 for install), ShaperBox 3, Pro-MB.

## Setup

- Track **Bass**: `bass_dc_marked.wav` at 1.1.1. Device: **PDC Host** containing **Pro-MB** (lookahead on, latency X) → **ShaperBox 3** (tempo sync, 1/4, the duck shape from method.md).
- PDC Host's row for ShaperBox should show "song position −X".

## Runs

| Run | How playback starts | Expected |
| --- | --- | --- |
| A | Export from 1.1.1 (the render starts at position 0, so ShaperBox's first block is at −X) | All beats from 1.2 within ±1 sample. Beat 1.1: note what happens |
| B | Play from 1.1.1 in real time and resample on a second track (Audio From = Bass, record), then export that recording | Same as A; checks real-time playback, not just export |
| C | Start playback at 3.2.1 (mid-bar) in real time, record as in B | First beat after the start within ±1 sample |
| D | Loop brace 1.1.1 to 3.1.1, play in real time through at least two loop passes, record as in B | Beat 1.1 of the second pass within ±1 sample. ShaperBox sees the wrapped position (near 3.1) for the first X samples of the pass |
| E | As A, with ShaperBox set to a 1-bar cycle instead of 1/4 | Bar starts within ±1 sample; checks the shifted bar position (ppqPositionOfLastBarStart) |

For B to D, the recording track has its own latency; measure the recording with `--kind click` on the bass markers first. If the markers are not at offset 0, subtract their offset from the duck offsets.

Also note in each run whether ShaperBox **shows** anything odd at negative positions (playhead display jumping, a stuck shape) and whether Pro-MB behaves differently (it should not use song position at all).

## Pass criteria

All measured beats within ±1 sample in runs A–E. If beat 1.1 fails in A or C because of the negative position, that is acceptable for v1 if it is the only failure. Record it and decide whether to clamp positions at zero (the cost: the first X samples of the shape are wrong instead).

## Results

| Date | Live | Buffer | Run | X (smp) | Marker offset | Summary line | Notes |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 2026-12-18 | 12.4.17 | 128 | A (export from 1.1.1) | 960 | – (export) | mean +0.48 smp, min +0, max +1, 31/31 within ±1 | Same as no-latency baseline; beat 1.1 also correct (duck length 2907 vs 2906). [Log](runs/TP-04-2026-12-17.md) |
| 2026-12-18 | 12.4.17 | 128 | B (real time from 1.1.1, resampled) | 960 | −1.00 (kick clicks, 31/31) | duck beats 1.2–8.4 mean −0.52, min −1, max 0 | Corrected +0.48, same as A. Pass. [Log](runs/TP-04-2026-12-17.md) |
| 2026-12-18 | 12.4.17 | 128 | C (real time from 3.2.1, resampled) | 960 | 0.00 (kick, 22/22) | duck beats 3.3–8.4 mean +0.23, min 0, max +1 | First duck at 3.2 correct by hand (+2907). Pass. [Log](runs/TP-04-2026-12-17.md) |
| 2026-12-18 | 12.4.17 | 128 | D (loop 1.1.1–3.1.1, last of ≥3 passes) | 960 | +1 (kick, 9/9) | duck 1.2–3.1 mean +1.50; corrected +0.50, all within ±1 | Beat 1.1 after the wrap correct by hand (silent +1 to +2908). Pass. [Log](runs/TP-04-2026-12-17.md) |
| 2026-12-18 | 12.4.17 | 128 | E (1-bar cycle, export) | 960 | – (export) | `--every 4`: mean +0.57, min 0, max +1, 7/7 within ±1 | Same offsets as A on the downbeats; bar 1 correct by hand. Pass. [Log](runs/TP-04-2026-12-17.md) |

**Status: complete (2026-12-18). Pass.** [Conclusion](runs/TP-04-2026-12-17.md#tp-04-conclusion).
