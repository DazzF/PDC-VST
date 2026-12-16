# TP-02: Live 12 aligns a sidechain with the first device on the receiving track

> **Complete, pass.** No placement of latency moved the sidechain. [Conclusion](runs/TP-02-2026-12-16.md#tp-02-conclusion).

Answers open question 1. The host's design assumes that the sidechain Live delivers to the *first* device on a track is aligned with that track's audio. If it is not, PDC Host's input already carries an offset before any hosted plugin.

Method: [method.md](method.md). Needs: ShaperBox 3, Pro-MB (any latent plugin will do for the sender side).

## Setup

- Track **Kick**: `kick_clicks.wav` at 1.1.1.
- Track **Bass**: `bass_dc_marked.wav` at 1.1.1. **ShaperBox 3 first and only device**, audio trigger mode, sidechain Audio From = Kick.
- Track **Other**: any clip. Used to add latency elsewhere in the set.

## Runs

| Run | Change | What it shows |
| --- | --- | --- |
| A | Nothing else in the set | Baseline offset D (ShaperBox's own trigger response) |
| B | Pro-MB with lookahead on the **Kick** track, after the clip (pre the sidechain tap) | Does Live compensate latency on the *sending* track? |
| C | Pro-MB with lookahead on the **Other** track only | Does unrelated latency in the set move the sidechain? |
| D | Pro-MB with lookahead on the **Bass** track, *after* ShaperBox | Does latency after the receiver move the sidechain? |
| E | Sidechain Audio From = Kick, tap point **Pre FX**, with Pro-MB on Kick as in B | Pre FX should be early by Kick's latency unless Live compensates taps |

Export the Bass track for each run and measure `--kind duck`.

## Pass criteria

Live aligns the sidechain with the first device if runs B, C and D all have the same mean offset as run A, ±1 sample. Run E is informational: record what it does.

If B differs from A by Kick's latency, Live does not compensate the sending side, and the host's setup guide must tell users to keep the kick track free of latent devices or to tap Pre FX.

## Results

| Date | Live | Buffer | Run | Latencies (Kick / Bass / Other) | Summary line | Notes |
| --- | --- | --- | --- | --- | --- | --- |
| 2026-12-16 | 12 Suite | 128 | D (Pro-MB after ShaperBox on Bass) | 0 / 960 after / 0 | mean −96.00 smp, min −96, max −96, 0/31 within ±1 | Same as TP-01 2a. [Log](runs/TP-02-2026-12-16.md) |
| 2026-12-16 | 12 Suite | 128 | A (baseline) | 0 / 0 / 0 | mean −96.00 smp, min −96, max −96, 0/31 within ±1 | Baseline D = −96. D − A = 0. [Log](runs/TP-02-2026-12-16.md) |
| 2026-12-16 | 12 Suite | 128 | B (Pro-MB on Kick, Post FX tap) | 960 / 0 / 0 | mean −96.00 smp, min −96, max −96, 0/31 within ±1 | B − A = 0: sending-side latency compensated. [Log](runs/TP-02-2026-12-16.md) |
| 2026-12-16 | 12 Suite | 128 | E (Pro-MB on Kick, Pre FX tap) | 960 / 0 / 0 | mean −96.00 smp, min −96, max −96, 0/31 within ±1 | E − A = 0: Pre FX tap also compensated. [Log](runs/TP-02-2026-12-16.md) |
| 2026-12-16 | 12 Suite | 128 | C (Pro-MB on an unrelated track) | 0 / 0 / 960 | mean −96.00 smp, min −96, max −96, 0/31 within ±1 | C − A = 0. [Log](runs/TP-02-2026-12-16.md) |

**Status: complete (2026-12-16). Pass.** B, C, D and E all equal A (−96). Live aligns the sidechain with the receiving device wherever latency sits. [Conclusion](runs/TP-02-2026-12-16.md#tp-02-conclusion).
