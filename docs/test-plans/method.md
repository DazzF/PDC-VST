# Measurement method

Every test plan uses the same method, so results can be compared. The idea: feed Live signals whose timing is known to the sample, export the result, and measure where events land against the beat grid.

## Why exports

Live's export renders with delay compensation applied, so sample 0 of an exported file is exactly bar 1, beat 1 (when the export starts at 1.1.1), whatever latency the set has. A duck that should start on the beat should be at an exact multiple of samples-per-beat in the export. Any difference is the timing error this project is about.

## Session settings

| Setting | Value | Where |
| --- | --- | --- |
| Sample rate | 48 000 Hz (or pass `--rate` to the scripts) | Settings › Audio |
| Tempo | 124 BPM (or pass `--bpm`) | Transport |
| Time signature | 4/4 | Transport |
| Buffer size | Note it in the results; repeat key tests at two sizes (e.g. 128 and 1024) | Settings › Audio |
| Clip fades | **Off**: "Create fades on clip edges" | Settings › Record, Warp & Launch |
| Warp | **Off** on every test clip | Clip view |
| Reduced latency when monitoring | **Off** | Options menu |
| Track monitoring | Off or Auto, with no input monitoring | Track I/O |

Clips fades would round the edges of the DC signal, and warping could move samples, so both must be off.

## Test signals

Generate once per sample rate and tempo:

```powershell
python -I tools/make_test_signals.py --out signals --rate 48000 --bpm 124 --bars 8
```

| File | Content | Used as |
| --- | --- | --- |
| `kick_clicks.wav` | One single-sample click (1.0) on every beat | Kick, sidechain source |
| `bass_dc.wav` | Constant 0.5 (DC) | Bass: a duck shows as a sharp step down |
| `bass_dc_marked.wav` | DC 0.5 with a one-sample spike to 1.0 on every beat | Bass, when you also want to check the bass itself is on the grid |
| `grid_click_bar.wav` | One click per bar | Song-position checks |

Drop each clip at 1.1.1 with warp off. DC is used instead of a real bass because it makes the start of a duck readable to the sample. Pro-MB should pass DC unchanged as long as no band covers 0 Hz and nothing is compressing; the plans set it up that way. Check it once: with ShaperBox off, export the bass and confirm the level stays at 0.5 (the script reports no ducks).

## ShaperBox 3 settings for a measurable duck

- Volume shaper only; other shapers off.
- Shape: a hard step. −inf (silence) at the start of the cycle for a short part of it (1/16 of the cycle works), then a vertical step to 0 dB for the rest. Only the *start* of the duck is measured, so its length does not matter.
- Leave the **Volume** slider next to the shape at its default (50 %). It sets the shape's floor, not the duck depth; at 100 % the shape goes flat and there is no duck.
- Smoothing: 0 (or the lowest setting). Mix 100 %.
- Tempo-sync mode: one cycle per beat (1/4).
- Audio trigger mode: sidechain input, threshold low enough for the clicks, no trigger smoothing or lookahead if the option exists.

Note ShaperBox's own reported latency in every test (16 samples at 48 kHz in session 1). If it is not zero, it is not a defect in itself; record it so it can be separated from the upstream offset. In session 1 it did not add to the measured error.

## Reading device latency in Live

Hover over a device's title bar; Live shows the device's latency in the status bar. See Ableton's article [Viewing the latency of a plugin or Live device](https://help.ableton.com/hc/en-us/articles/360001820360-Viewing-the-latency-of-a-plugin-or-Live-device). Record values in samples.

**A switched-off device keeps its latency.** Turning a device off with its power button does not remove its latency from Live's compensation (Pro-MB off still reported 960 samples in session 1). For a true "no latency ahead" baseline, delete the device.

## Exporting

File › Export Audio/Video:

- Rendered track: the single track being measured (or All Individual Tracks).
- Render start: **1.1.1**. Length: the clip length (8 bars by default).
- Sample rate: same as the session. Bit depth: 24 or 32 (both readable by the script).
- Normalize, dither, convert to mono, render as loop: **all off**.

Save exports under `results/<test id>/` with a name that says the variant, e.g. `results/TP-02/tempo-sync_lookahead-on.wav`. Exported audio is not committed; the result tables in each plan are.

Live appends the track name to the file name (`1a_promb-off Bass.wav`) and may save into the last-used folder. Check where the file landed and rename or move it before measuring.

## Measuring

```powershell
python -I tools/measure_offsets.py results/TP-02/tempo-sync_lookahead-on.wav --bpm 124 --kind duck
```

- **Installing PDC Host for Live tests:** point Live's VST3 Plug-In Custom Folder (Settings › Plug-Ins) at `build/PdcHost_artefacts/Release/VST3`, then Rescan. Live lists it as **PDC** under Plug-Ins › **OTG** (before 2026-12-18: "PDC Host" under PDC-VST). No admin rights needed, and every Release build is picked up. Close any set using PDC Host before rebuilding, or the linker cannot replace the file.
- **Real-time runs (resampling):** record the track under test and the Kick track at the same time onto two new audio tracks (Audio From = track, Post FX, Monitor Off; Ctrl-click to arm both when Exclusive Arm is on). Export each recording from 1.1.1. Measure the kick recording with `--kind click`: its offset is the recording path's own delay (−1 or 0 samples in Live 12.4.17 at buffer 128, varying by take). Subtract it from the duck offsets. Ignore a 'duck' at the clip's end (the bass clip stops at 9.1.1).
- **Reference Live set:** [`tests/Ableton Test Project/`](../../tests/Ableton%20Test%20Project/) holds the set used for TP-01 and TP-02 (Live 12.4.17, saved at the end of TP-02). It loads the signals from `../../signals/`, so generate them first with `tools/make_test_signals.py --out signals`. Plugin states (Pro-MB, ShaperBox 3) are stored in the set; the plugins themselves must be installed.
- `--kind duck` finds where a steady signal steps down; `--kind click` finds single-sample spikes.
- Only events within `--window-ms` (default 40 ms) of a beat are counted. If the expected offset is larger (e.g. linear-phase Pro-MB at 84 ms), raise it, e.g. `--window-ms 150`. Keep it under half a beat (242 ms at 124 BPM).
- The offset is the event's sample minus the grid sample. **Negative = early** (the fault this project fixes); positive = late.
- The summary line gives mean, min, max and how many beats were within ±1 sample. Beat 1.1 often shows "-" because a duck in the first 64 samples cannot be measured.
- Offsets alternate by one sample (e.g. −959/−960) because a beat is a fractional number of samples (23225.806 at 124 BPM, 48 kHz) and both the grid and the plugin round it. Read the mean.
- An early duck can silence the grid marker in `bass_dc_marked.wav`, so `--kind click` finds nothing. To check export alignment, export once with ShaperBox off and measure `--kind click`: every marker should be at 0.
- `--csv file.csv` writes the per-beat table if you want it in a spreadsheet.

Expected result if the problem statement is right: in the uncorrected chain, `mean ≈ −X`, where X is the latency of the devices ahead of ShaperBox, in samples.

## Recording results

Each plan ends with a results table. Fill in one row per run with date, Live version, buffer size, the latencies you read in Live and the summary line from the script. If a run surprises you, keep the export and note its file name.
