# TP-01: Reproduce the offset in Live 12 without the host

> **Complete.** Only tempo sync fails (−X exactly). Live compensates audio sidechain and MIDI triggers. [Conclusion](runs/TP-01-2026-12-16.md#tp-01-conclusion).

Confirms the problem statement's claims with measurements before relying on them. The sidechain claim in particular is marked "still needs a controlled test" in the problem statement.

Method: [method.md](method.md). Needs: Pro-MB, ShaperBox 3.

## Questions

1. Does ShaperBox 3 in tempo-sync mode after Pro-MB (lookahead on) duck early by exactly Pro-MB's latency X?
2. Does it also duck early by X in audio sidechain trigger mode?
3. Does it duck early in MIDI trigger mode?
4. Is the error exactly X, or X plus something else (ShaperBox's own latency, buffer size)?

## Setup

- Track **Kick**: `kick_clicks.wav` at 1.1.1. No devices.
- Track **Bass**: `bass_dc_marked.wav` at 1.1.1. Devices in order: **Pro-MB** → **ShaperBox 3**.
- Pro-MB: one band at 1–4 kHz, threshold 0 dB (no gain reduction on DC), **Lookahead on**, phase mode **Dynamic Phase**. Read its latency in Live: this is X.
- ShaperBox 3: as in method.md, "a measurable duck".

## Runs

Export the Bass track for each run. Measure with `--kind duck` on channel 0. As a check, also measure `--kind click` on the same export: the bass markers should be at offset 0, which proves the export is aligned.

| Run | ShaperBox mode | Pro-MB | Expected if the problem is real |
| --- | --- | --- | --- |
| 1a | Tempo sync, 1/4 | Bypassed (device off) | ≈ 0 |
| 1b | Tempo sync, 1/4 | Lookahead on | −X |
| 1c | Tempo sync, 1/4 | Lookahead on, linear phase (larger X) | −X (new X) |
| 2a | Audio trigger, sidechain Audio From = Kick | Bypassed | ≈ 0, or ShaperBox's own trigger delay D |
| 2b | Audio trigger, sidechain Audio From = Kick | Lookahead on | −X (+ D) |
| 3a | MIDI trigger, a MIDI track with a note on every beat, MIDI To = Bass › ShaperBox | Bypassed | ≈ 0 |
| 3b | MIDI trigger, as 3a | Lookahead on | −X |

Repeat 1b and 2b at a second buffer size. If the offset changes with buffer size, note it: the problem statement assumes it does not.

**Note on "Bypassed":** turning a device off in Live keeps its latency (confirmed in session 1: Pro-MB off still reports 960 samples, and the duck is still −960). Run each "Bypassed" row twice: once with Pro-MB switched off, once with it deleted. Only the deleted run is a true baseline.

## Pass criteria

The problem is confirmed for a mode if the "on" run's mean offset is −X ± 1 sample after subtracting the matching "off" run's offset. Anything else is a finding to note in the problem statement.

## Results

| Date | Live | Buffer | Run | X (smp) | ShaperBox latency | Summary line from measure_offsets | Notes |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 2026-12-16 | 12 | 2048 | 1a (Pro-MB switched off) | 960 | 16 | mean −959.52 smp, min −960, max −959, 0/31 within ±1 | Switched-off device keeps its latency; full offset remains. [Log](runs/TP-01-2026-12-16.md) |
| 2026-12-16 | 12 | 2048 | 1b (Pro-MB on) | 960 | 16 | mean −959.52 smp, min −960, max −959, 0/31 within ±1 | Tempo-sync fault confirmed: −X. [Log](runs/TP-01-2026-12-16.md) |
| 2026-12-16 | 12 | 2048 | 1x align check (ShaperBox off, `--kind click`) | 960 | 16 | mean +0.00, 32/32 within ±1 | Export aligned to grid. [Log](runs/TP-01-2026-12-16.md) |
| 2026-12-16 | 12 | 2048 | 1a2 (Pro-MB deleted) | 0 | 16 | mean +0.48 smp, min 0, max +1, 31/31 within ±1 | True baseline on the grid; 1b − 1a2 = −960.0 = −X. [Log](runs/TP-01-2026-12-16.md) |
| 2026-12-16 | 12 Suite | 2048 | 1c (linear phase) | 4032 | 16 | mean −4031.52 smp, min −4032, max −4031, 0/31 within ±1 | −X exactly after baseline. [Log](runs/TP-01-2026-12-16.md) |
| 2026-12-16 | 12 Suite | 2048 | 2b (audio trigger, Pro-MB on) | 960 | 16 | mean −96.00 smp, min −96, max −96, 0/31 within ±1 | Only −2 ms, not −X. [Log](runs/TP-01-2026-12-16.md) |
| 2026-12-16 | 12 Suite | 2048 | 2a (audio trigger, Pro-MB deleted) | 0 | 977 (Audio mode) | mean −96.00 smp, min −96, max −96, 0/31 within ±1 | 2b − 2a = 0: Live aligns the sidechain; sidechain claim not reproduced. [Log](runs/TP-01-2026-12-16.md) |
| 2026-12-16 | 12 Suite | 2048 | 3a (MIDI trigger, Pro-MB deleted) | 0 | 305 (MIDI mode) | mean −94.52 smp, min −95, max −94, 0/31 within ±1 | MIDI baseline. [Log](runs/TP-01-2026-12-16.md) |
| 2026-12-16 | 12 Suite | 2048 | 3b (MIDI trigger, Pro-MB on) | 960 | 305 (MIDI mode) | mean −94.52 smp, min −95, max −94, 0/31 within ±1 | 3b − 3a = 0: Live delays MIDI; MIDI fault not reproduced. [Log](runs/TP-01-2026-12-16.md) |
| 2026-12-16 | 12 Suite | 128 | 1b-128 (tempo sync, Pro-MB on) | 960 | 16 | mean −959.52 smp, min −960, max −959, 0/31 within ±1 | Same as at 2048. [Log](runs/TP-01-2026-12-16.md) |
| 2026-12-16 | 12 Suite | 128 | 2b-128 (audio trigger, Pro-MB on) | 960 | 977 (Audio mode) | mean −96.00 smp, min −96, max −96, 0/31 within ±1 | Same as at 2048. [Log](runs/TP-01-2026-12-16.md) |
| 2026-12-16 | 12 Suite | 128 | 3b-128 (MIDI trigger, Pro-MB on) | 960 | 305 (MIDI mode) | mean −94.52 smp, min −95, max −94, 0/31 within ±1 | Same as at 2048. [Log](runs/TP-01-2026-12-16.md) |

**Status: complete (2026-12-16).** Tempo sync: −X exactly, independent of buffer size. Audio sidechain and MIDI trigger: no error; Live delays both to the receiving device. See the [conclusion in the run log](runs/TP-01-2026-12-16.md#tp-01-conclusion).
