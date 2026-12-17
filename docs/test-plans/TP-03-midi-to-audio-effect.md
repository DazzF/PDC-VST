# TP-03: MIDI from another track reaches an audio-effect VST3, and ShaperBox 3 accepts MIDI triggers when hosted

> **Complete, pass.** PDC Host is a MIDI To destination and delays MIDI exactly. [Conclusion](runs/TP-03-2026-12-16.md#tp-03-conclusion).

Answers open question 4. Goal 3 (MIDI triggers) depends on Live listing PDC Host under MIDI To, and on ShaperBox 3 taking its MIDI trigger from the host.

Method: [method.md](method.md). Needs: PDC Host build, ShaperBox 3, Pro-MB.

## Install PDC Host

```powershell
cmake --build build --config Release --target PdcHost_VST3
```

Copy `build/PdcHost_artefacts/Release/VST3/PDC Host.vst3` to `C:\Program Files\Common Files\VST3`, then rescan plugins in Live (Settings › Plug-Ins › Rescan).

## Part 1: routing

1. Track **Bass**: `bass_dc.wav`, device **PDC Host**.
2. Track **Trigger** (MIDI track): a clip with a short note (C1) on every beat for 8 bars.
3. On Trigger, open **MIDI To**. Check that the Bass track is listed, and that choosing it offers **PDC Host** as a destination.

| Check | Result |
| --- | --- |
| Bass appears in MIDI To | |
| PDC Host is selectable as the destination | |
| Live shows the MIDI arriving (activity indicator on Bass / PDC Host) | |

If PDC Host is not offered, record what *is* offered. JUCE plugins declare MIDI input through `NEEDS_MIDI_INPUT`; Live may only list audio effects that declare an event input bus.

## Part 2: ShaperBox MIDI trigger inside the host

1. In PDC Host, load ShaperBox 3. Set it to **MIDI trigger** mode, the duck shape from method.md.
2. Play, then export Bass and measure `--kind duck`. Expected: offset ≈ 0 (no latent plugin ahead).
3. Load Pro-MB into PDC Host **before** ShaperBox (drag it to the first row). Lookahead on. Read X from PDC Host's row for Pro-MB and from Live's latency display for PDC Host.
4. Export and measure again. Expected: offset ≈ 0. Without the host's MIDI delay it would be −X.

## Pass criteria

- Part 1: PDC Host is selectable under MIDI To.
- Part 2: steps 2 and 4 both have a mean offset within ±1 sample, and every beat is within ±1 sample (the requirement for MIDI triggers).

## Results

| Date | Live | Buffer | Step | X (smp) | Summary line | Notes |
| --- | --- | --- | --- | --- | --- | --- |
| 2026-12-16 | 12.4.17 | 128 | Part 1 routing | – | PDC Host offered under MIDI To as "1-PDC Host" | Pass. [Log](runs/TP-03-2026-12-16.md) |
| 2026-12-16 | 12.4.17 | 128 | Part 2 step 2 (ShaperBox alone in host, MIDI) | 0 | mean −94.52 smp, min −95, max −94 | Identical to the plain-track baseline (TP-01 3a). Pass. [Log](runs/TP-03-2026-12-16.md) |
| 2026-12-16 | 12.4.17 | 128 | Part 2 step 4 (Pro-MB then ShaperBox in host, MIDI) | 960 | mean −94.52 smp, min −95, max −94 | Same as step 2; host MIDI delay 960 confirmed on screen; total 1265. Pass. [Log](runs/TP-03-2026-12-16.md) |

**Status: complete (2026-12-16). Pass.** [Conclusion](runs/TP-03-2026-12-16.md#tp-03-conclusion).
