# TP-06: Reference case with PDC Host (v1 acceptance)

> **Complete: all 12 checks pass** in Live 12.4.17 at buffers 128 and 2048. [Conclusion](runs/TP-06-2026-12-18.md#tp-06-conclusion).

Checks the v1 success measures in the problem statement's "Requirements and success measures" table with the reference chain Pro-MB → ShaperBox 3, order unchanged, lookahead on.

Method: [method.md](method.md). Needs: PDC Host build (see TP-03 for install), Pro-MB, ShaperBox 3. Run TP-01 first so the uncorrected offset is known.

## Setup

- Track **Kick**: `kick_clicks.wav`.
- Track **Trigger** (MIDI): a note on every beat. MIDI To = Bass › PDC Host.
- Track **Bass**: `bass_dc_marked.wav`. **PDC Host first on the track.** Sidechain Audio From = Kick.
- In PDC Host: load Pro-MB (lookahead on, set up as in TP-01), then ShaperBox 3.

## Checks

| # | Requirement | Steps | Pass when |
| --- | --- | --- | --- |
| 1 | Hosts VST3s in series | Open both plugin windows with Edit; change settings; load a preset in each; automate nothing yet | Both editors work; presets load |
| 2 | Reads hosted latency | Compare PDC Host's row for Pro-MB with Pro-MB's latency in a plain Live track (TP-01's X) | Equal |
| 3 | Reports total latency | Hover PDC Host's title bar in Live | Equals the sum of the rows (Pro-MB's X + ShaperBox's latency) |
| 4 | Tempo-sync aligned | ShaperBox in tempo sync. Export Bass, `--kind duck` | All beats from 1.2 within ±1 sample |
| 5 | Audio sidechain aligned | ShaperBox in audio trigger mode. Export, `--kind duck` | Mean equals TP-02's baseline D ±1 sample (i.e. same as with no latency ahead) |
| 6 | MIDI trigger aligned | ShaperBox in MIDI trigger mode. Export, `--kind duck` | All beats within ±1 sample |
| 7 | Tracks latency changes | During playback toggle Pro-MB lookahead off and on, and switch phase mode. Then export again | PDC Host's rows and Live's latency for PDC Host update. Export as in 4 still passes after each change. Note any dropout when the latency changes |
| 8 | Bypass keeps timing | Switch Pro-MB's row Off in PDC Host, export with ShaperBox in tempo sync | Still within ±1 sample; Live's latency for PDC Host unchanged; no dropout when toggling |
| 9 | Reorder | Drag ShaperBox above Pro-MB | ShaperBox's row shows offset 0; Pro-MB's shows ShaperBox's latency. Live's latency for PDC Host unchanged. Export: duck within ±1 sample (no latency ahead of it now) |
| 10 | Saves and recalls state | Set distinctive settings in both plugins, bypass one, save the set, close Live, reopen | Same plugins, order, settings and bypass; check 4 still passes |
| 11 | Missing plugin kept | Copy the set to a machine without ShaperBox (or temporarily remove its VST3 and rescan), open, save as a new set, restore the plugin and reopen the new set | First open shows "Missing: ShaperBox 3" passing audio; after restoring, settings are intact |
| 12 | Buffer sizes | Repeat 4–6 at a second buffer size | Same results |

## Results

| Date | Live | Buffer | Check | Values / summary line | Pass? | Notes |
| --- | --- | --- | --- | --- | --- | --- |
| 2026-12-18 | 12.4.17 | 128 | 4 Tempo-sync aligned | mean +0.48 smp, min +0, max +1, 31/31 within ±1 (TP-04 run A) | **Pass** | Uncorrected was −959.52. [Log](runs/TP-04-2026-12-17.md) |
| 2026-12-18 | 12.4.17 | 128 | 3 Reports total latency | Live: 976 samples (20.3 ms); host total 976 = 960 + 16 | **Pass** | [Log](runs/TP-06-2026-12-18.md) |
| 2026-12-18 | 12.4.17 | 128 | 5 Audio sidechain aligned | mean −96.00, min −96, max −96 (= TP-02 baseline D); ShaperBox delay 960, total 1937 | **Pass** | [Log](runs/TP-06-2026-12-18.md) |
| 2026-12-18 | 12.4.17 | 128 | 8 Bypass keeps timing | Pro-MB bypassed: mean +0.48, 31/31 within ±1; latency 976 in host and Live, unchanged; no dropout when toggling during playback | **Pass** | [Log](runs/TP-06-2026-12-18.md) |
| 2026-12-18 | 12.4.17 | 128 | 9 Reorder | ShaperBox first: delay 0; Pro-MB: delay 16; total and Live 976 unchanged; duck +0.48, 31/31 | **Pass** | [Log](runs/TP-06-2026-12-18.md) |
| 2026-12-18 | 12.4.17 | 128 | 7 Tracks latency changes | During playback: Linear Phase → host 4032/4048, Live updated, duck +0.48; lookahead off → 0/16, duck +0.48; no dropouts heard | **Pass** | [Log](runs/TP-06-2026-12-18.md) |
| 2026-12-18 | 12.4.17 | 128 | 10 Saves and recalls state | Quit and reopen: order, Pro-MB bypass, latency 1937, Pro-MB Range +6 dB, ShaperBox mode and trigger settings restored; audio-trigger duck −96 after reopening = −96 before | **Pass** | Trigger filter changed for the test delayed detection by 2 smp until reset. [Log](runs/TP-06-2026-12-18.md) |
| 2026-12-18 | 12.4.17 | 2048 | 11 Missing plugin kept | ShaperBox VST3 renamed: "Missing: ShaperBox 3" placeholder, audio passes, total 960; saved as new set; plugin restored: "DJ Noise Chops" and all tabs intact | **Pass** | [Log](runs/TP-06-2026-12-18.md) |
| 2026-12-18 | 12.4.17 | 2048 | 1 Hosts VST3s in series | Both editors work; presets "1 Full Band" (Pro-MB) and "DJ Noise Chops" (ShaperBox) loaded and audible; host followed the preset's latency change 305 → 16 (total 1265 → 976) | **Pass** | [Log](runs/TP-06-2026-12-18.md) |
| 2026-12-18 | 12.4.17 | 2048 | 12 Buffer sizes | Sync +0.48 (31/31), audio −96.00, MIDI −94.52: identical to buffer 128 | **Pass** | [Log](runs/TP-06-2026-12-18.md) |

**Status: complete (2026-12-18). All 12 checks pass.** [Conclusion](runs/TP-06-2026-12-18.md#tp-06-conclusion).
