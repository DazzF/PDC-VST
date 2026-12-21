# Project journal

A dated record of what was done, decided and found, newest last. Detail lives in the linked documents; this file is the thread that ties them together. Add an entry whenever work is done, a decision is made or a test produces a result.

## 2026-12-16

### Project set up
- Problem statement written (by @Darren) and copied into [docs/problem-statement.md](problem-statement.md).
- Repo created with folders for host, sender (v2), shared code, host profiles, tests, tools and docs.

### Research: prior art
- [Prior art: plugin chainers](research/2026-12-16-prior-art-plugin-chainers.md).
- **Finding:** Blue Cat's PatchWork documents that the external sidechain is "distributed dry to all plug-ins", so it has the same fault. Neither PatchWork nor DDMF Metaplugin documents a per-plugin song position shift. Metaplugin's graph might align sidechain pins; untested (TP-07).
- Answers open question 2 (ticked in the problem statement).

### Research: JUCE AudioProcessorGraph
- [JUCE AudioProcessorGraph latency](research/2026-12-16-juce-audioprocessorgraph-latency.md), from the JUCE 8.0.13 source in `C:\Development\JUCE-8.0.13`.
- **Finding:** the graph delays every node input to match the latency ahead of it, so the sidechain is aligned per hosted plugin automatically. It does not delay MIDI, gives every node the same playhead, and does not rebuild when a hosted latency changes.

### Decision: ADR 0001
- [Build the chain on AudioProcessorGraph with a slot wrapper per hosted plugin](decisions/0001-graph-with-slot-wrappers.md). The slot shifts song position and delays MIDI; the chain rebuilds on latency changes.

### Build: scaffold
- CMake project, JUCE 8.0.13 (local or fetched). Builds with Visual Studio 2026 Build Tools; CMake and Ninja are bundled with them (no separate install).
- PDC Host VST3 (stereo in/out, stereo sidechain, MIDI in), `Chain`, `SlotProcessor`, `ShiftedPlayHead`, `MidiDelayQueue`, minimal editor.
- Unit tests confirm that a plugin after a 100-sample-latency stub receives audio, sidechain and MIDI 100 samples late, and song position 100 samples back.

### Build: state save and recall
- `ChainState` saves each slot's plugin description, state and bypass as XML in the host's state. Missing plugins become pass-through placeholders that keep their saved settings.

### Build: bypass, remove, reorder
- Bypass skips the hosted plugin but delays audio by its latency, so timing and reported latency do not change and Live never re-compensates.
- Editor rows: drag handle, On toggle, Edit, Remove. 30 unit tests, 136 checks, all passing.

### Test plans
- [Test plans](test-plans/README.md) TP-01 to TP-07 and a shared [method](test-plans/method.md): sample-accurate signals, export from 1.1.1, `tools/measure_offsets.py` reports offsets from the grid in samples. Tools checked against synthetic files with known offsets.

### TP-01 session 1 (complete)
- Run log: [runs/TP-01-2026-12-16.md](test-plans/runs/TP-01-2026-12-16.md).
- Setup: Live 12, ASIO "Studio USB", 48 kHz, buffer 2048, 124 BPM.
- Pro-MB (one band 1–4 kHz, threshold 0 dB, Dynamic Phase, lookahead 20 ms) reports **X = 960 samples (20 ms)**. ShaperBox 3 reports **16 samples (0.33 ms)**.
- **Finding:** Live keeps a device's latency when it is switched off (Pro-MB off still reports 960 samples).
- **Finding (run 1a):** with Pro-MB switched **off**, ShaperBox in tempo sync still ducks **−960 samples (−20 ms) early on every beat** (−959/−960, rounding of 23225.8 samples per beat). A switched-off latent device causes the full offset. ShaperBox's own 16 samples do not appear in the error.
- **Finding (run 1b):** with Pro-MB **on**, the duck is again **−960 samples** on every beat, identical to 1a. **The tempo-sync failure mode in the problem statement is confirmed: the error is exactly X.**
- **Check (run 1x):** with ShaperBox off, all 32 grid markers in the export are at offset 0, and Pro-MB passes the DC unchanged. Exports are sample-aligned, so the −960 is genuinely ShaperBox being early.
- **Finding (run 1a2, true baseline):** with Pro-MB deleted, ShaperBox ducks on the grid (0/+1 sample). Run 1b minus baseline = **−960.0 samples = −X exactly**. TP-01 question 1 answered: yes.
- **Finding (run 1c):** Pro-MB in linear phase reports **4032 samples (84 ms)**; the duck is **−4032.0** after baseline. The error is always the full latency ahead of ShaperBox, whatever it is.
- **Finding (run 2b, audio sidechain trigger, Pro-MB on):** the duck is only **−96 samples (−2.000 ms)**, constant on every beat, **not −960**. Live appears to delay the kick sidechain to match Pro-MB's latency. Pending the 2a baseline, the problem statement's sidechain claim does not reproduce in this setup.
- **Finding (run 2a, audio trigger baseline):** with Pro-MB deleted the duck is again **−96 samples**, so **2b − 2a = 0**. Live delays an external sidechain to match the latency ahead of the receiving device on the same track. **The problem statement's sidechain claim is refuted for this setup**; a note was added to the problem statement. ShaperBox reports **977 samples** of latency in Audio mode (16 in Sync mode).
- **Implication:** for the audio sidechain, Live already does what step 4 of the design does, *for devices placed directly on the track*. Inside PDC Host, Live cannot see the hosted chain, so the host's own per-plugin sidechain delay is still needed there. The strongest case for the project is now tempo sync (and MIDI triggers, untested).
- **Run 3a (MIDI trigger baseline, no Pro-MB):** duck at **−94.5 samples (≈ −2 ms)**, constant. ShaperBox reports **305 samples** in MIDI mode. Baseline for 3b.
- **Finding (run 3b, MIDI trigger, Pro-MB on):** identical to 3a, **3b − 3a = 0**. Live delays MIDI To by the latency ahead of the receiving device too.
- **TP-01 conclusion at buffer 2048:** only **tempo sync** fails (−X exactly). Live compensates the audio sidechain and MIDI triggers per device, but does not shift the song position. Problem statement note updated.
- **Implication for the design:** the core value of PDC Host in Live is the **per-plugin song position shift**. The per-plugin sidechain and MIDI delays are still needed *inside* the host (Live cannot see the hosted chain), but they recreate what Live already does on a plain track rather than fixing a Live fault. Worth revisiting the positioning and, possibly, a lighter "song position only" design (see TP-04/TP-05).
- **Run 1b-128:** at buffer 128 the tempo-sync duck is again **−960**, identical to buffer 2048. Independent of buffer size.
- **Run 2b-128:** audio trigger at buffer 128 is again **−96** (same as 2a/2b). Independent of buffer size.
- **Run 3b-128:** MIDI trigger at buffer 128 again **−94.5**, same as at 2048.
- **TP-01 complete.** Tempo sync: −X exactly, independent of buffer size. Audio sidechain and MIDI triggers: no error, Live delays both to the receiving device. Open question 1 ticked in the problem statement (Live aligns a sidechain with any device on the track). [Conclusion](test-plans/runs/TP-01-2026-12-16.md#tp-01-conclusion).
- **Next:** TP-02 runs B and E (latency on the sending track, Pre FX tap); then TP-03, TP-04 and TP-06 with a Release build of PDC Host.

### TP-02 session 1 (complete)

- Started straight after TP-01 in the same Live set, at buffer 128. Run order D, A, B, E, C to minimise changes. [Run log](test-plans/runs/TP-02-2026-12-16.md).
- **TP-02 run D:** Pro-MB after ShaperBox on Bass: −96, unchanged. Latency after the receiver does not move the sidechain.
- **TP-02 run A (baseline):** −96, so D − A = 0.
- **TP-02 run B:** Pro-MB (960) on the Kick track, Post FX tap: −96, B − A = 0. Live compensates latency on the sending track.
- **TP-02 run E:** Pre FX tap with Pro-MB on Kick: −96, E − A = 0. Live compensates Pre FX taps too.
- **TP-02 run C:** Pro-MB on an unrelated track: −96, C − A = 0.
- **TP-02 complete, pass.** Live aligns the sidechain with the receiving device wherever latency sits (sender pre/post tap, receiver before/after, elsewhere). The host's sidechain input is therefore aligned, and its per-slot sidechain delay is the right correction. [Conclusion](test-plans/runs/TP-02-2026-12-16.md#tp-02-conclusion).
- **Next:** build a Release of PDC Host and run TP-03, TP-04, TP-06 (TP-05 before v2).
- **Saved the Live set** to `tests/Ableton Test Project/` and committed it. Its `Creator` attribute gives the exact Live version: **12.4.17**, now recorded in the TP-01 and TP-02 logs. Samples are referenced relatively from `signals/` (regenerated, gitignored).

### TP-03 session 1 (complete)

- Built PDC Host in Release (no warnings); unit tests 30/136 pass. The system VST3 folder needs elevation, so the user installs it from an admin PowerShell. [Run log](test-plans/runs/TP-03-2026-12-16.md).
- Note: the TP-03 plan's "expected offset ≈ 0" must be read relative to ShaperBox's own MIDI response, −94.5 samples (TP-01 3a).
- PDC Host installed for Live by pointing the VST3 Custom Folder at the Release build output (the system VST3 folder needs admin). Recorded in method.md.
- **TP-03 Part 1 pass:** PDC Host (browser: Plug-Ins › PDC-VST) is offered under MIDI To as "1-PDC Host". Live also shows a Sidechain section on it.
- **TP-03 Part 2 run 1:** ShaperBox alone inside PDC Host, MIDI trigger: −94.52, identical to the plain-track baseline. MIDI reaches the hosted plugin with no added offset. Host reports 305 samples to Live.

## 2026-12-17

- **TP-03 Part 2 run 2 confirmed** by screenshot: Pro-MB first (960), ShaperBox second with MIDI delay 960 and song position −960, total 1265. Duck −94.52, identical to ShaperBox alone. **TP-03 complete, pass**: PDC Host delays MIDI exactly. First live confirmation that the host's per-slot correction works in Live.

### TP-04 session 1 (complete)

- Testing the tempo-sync fix: ShaperBox in Sync inside PDC Host behind Pro-MB. Target +0.48 (plain-track no-latency baseline); uncorrected −959.52. [Run log](test-plans/runs/TP-04-2026-12-17.md).

## 2026-12-18

- Machine rebooted mid TP-04; PDC Host came back empty. The set had not been saved since TP-02 (the `.als` contains no PDC Host), so Live's crash recovery restored the host as inserted. Not a state-save failure. **Follow-up idea:** have the host tell Live its state changed when the chain changes, so the set shows as modified. Re-setting up the chain, saving, and reopening as a quick state-recall check before run A.
- Chain rebuilt and saved; after closing and reopening the set, PDC Host restored Pro-MB → ShaperBox with ShaperBox still in Sync mode (latency 16), total 976. **State save/recall works in Live** (first pass of TP-06 check 10). Updated set committed.
- **Milestone — tempo-sync fault fixed in Live.** TP-04 run A: ShaperBox (Sync) inside PDC Host behind Pro-MB (960) ducks at **+0.48**, 31/31 beats within ±1, identical to having no latency ahead (uncorrected −959.52). Beat 1.1 also correct: ShaperBox handles the negative song position at the start of the render. Recorded as TP-06 check 4 pass.
- **TP-04 run B:** real-time playback, resampled onto new tracks. Recording path adds −1 sample (kick reference). Corrected duck +0.48, identical to the export. The fix holds in real time. Resampling method added to method.md.
- **TP-04 run C:** playback started mid-bar at 3.2.1: duck +0.23 (recording offset 0 this take), all within ±1; the first duck at 3.2 is correct. Pass.
- **TP-04 run D:** loop 1.1.1–3.1.1, last of ≥3 passes. Corrected duck +0.50, all within ±1; beat 1.1 straight after the wrap is in place (silent +1 to +2908 like every beat). Wrapped song position handled. Pass.
- **TP-04 run E:** 1-bar cycle: +0.57, 7/7, same downbeat offsets as run A; bar 1 correct. Pass.
- **TP-04 complete, pass.** The tempo-sync fault is fixed through PDC Host in every case tested (export, real time, mid-bar start, loop, 1-bar cycle). Open question 3 ticked.

### TP-06 session 1 (complete)

- Checks 2, 4 and 6 already pass from TP-03/TP-04; check 10 partly. Remaining order: 3, 5, 8, 9, 7, 10, 12, 1, 11. [Run log](test-plans/runs/TP-06-2026-12-18.md).
- **TP-06 check 3 pass:** Live shows 976 samples for PDC Host, equal to the host's total (960 + 16).
- **TP-06 check 5 pass:** audio sidechain (Kick) through PDC Host into ShaperBox behind Pro-MB: −96, same as no latency ahead. External sidechain confirmed on in the gear panel.
- **TP-06 check 8 pass:** bypassing Pro-MB in PDC Host keeps the duck at +0.48 and the latency at 976; no dropout when toggling during playback.
- **TP-06 check 9 pass:** reordered to ShaperBox → Pro-MB; offsets became 0 and 16, latency stayed 976, duck +0.48.
- **TP-06 check 7 pass:** Pro-MB latency changed during playback (960 → 4032 → 0); the host's rows and Live's latency followed, the duck stayed at +0.48 each time, and no dropouts were heard.
- **TP-06 check 10 pass:** after quitting and reopening, PDC Host restored order, bypass, latency and both plugins' settings; timing identical (−96). A no-duck export on the way was caused by the ShaperBox Input Filter I had chosen as a recall marker (it affects the audio trigger), not by the host; the high cut at 8.69 kHz also delayed detection by 2 samples.
- **TP-06 check 12 pass:** at buffer 2048 the three modes match buffer 128 exactly (sync +0.48, audio −96, MIDI −94.52).
- **TP-06 check 1 pass:** both editors work inside PDC Host; factory presets load and are audible; the host followed ShaperBox's latency change caused by its preset (305 → 16).
- **TP-06 check 11 pass:** with ShaperBox's VST3 renamed, PDC Host showed "Missing: ShaperBox 3" as a pass-through; a set saved in that state restored "DJ Noise Chops" intact once the plugin was back. ShaperBox version 3.6.3.
- **Milestone — TP-06 complete: all 12 v1 acceptance checks pass in Live 12.4.17.** PDC Host v1 meets its success measures with Pro-MB → ShaperBox 3.
- **Open follow-ups:** mark the Live set modified when the hosted chain changes; TP-05 (song position across tracks) before v2; TP-07 (Metaplugin/PatchWork comparison); horizontal rack UI and host profiles from the README's not-done list.
- **Fix: the Live set is now marked modified when the hosted chain changes** (add, remove, reorder, bypass, hosted parameter or preset changes), without marking it on open. Unit tests 31/149 pass; checked in Live (title `*` appears for each change, not on open). The follow-up from the reboot incident is closed.
- **Renamed in Live:** vendor **OTG**, plugin **PDC** (was "PDC Host" by "PDC-VST"). Bundle is now `PDC.vst3`; the manufacturer and plugin codes (Pdcv/Pdch), and so the VST3 class ID, are unchanged, so existing sets still find it. The old `PDC Host.vst3` was deleted from the build folder. Docs keep the project name PDC Host.
- **Plugin catalog, settings page and searchable picker** (ADR 0002): a gear opens Settings in the PDC window (Ableton-style **Plug-In Sources › Rescan Plug-Ins**); **Load plugin…** lists vendors, with search across names and vendors. The list is saved in `%APPDATA%\OTG\PDC\plugins.xml` and shared by every instance. The file chooser is gone.
- **First Rescan in Live crashed Live** (access violation). The in-process scan let Sylenth1's own message loop re-enter the scan timer, so a second plugin (Tonal Balance Control 3) started loading mid-load. A re-entry guard fixed that, but a scan outside Live then still crashed once on each of 7 plugins (Sylenth1, BEATMAKER, Steinberg Retrologue, Padshop, HALion Sonic, Groove Agent SE, Backbone).
- **Decision with the user: scan out of process.** New helper **PDCScanner.exe** ships inside `PDC.vst3` and reads one plugin file per process; up to 4 run at once, 60 s limit each, collected on a timer so the PDC window never waits. Unchanged files are not read again on Rescan. Full scan outside Live: **669 plugins, 3 failed** (Sylenth1, Massive X, vstviewer), no crash; the 6 others that crashed in-process are read fine by the helper. Second scan ~8 s. Unit tests 35/167 pass. ADR 0002 revised.
- A test process left from the in-process scans hung on exit and could not be stopped (Windows reports it gone but it keeps its file); the locked `PdcTests.exe` was renamed `PdcTests.stuck-old.exe` to rebuild. It should clear on reboot.

## 2026-12-19

- **Live check of the helper scan (2026-12-18 evening):** Settings showed "Not scanned yet"; Rescan in Live found **669 plug-ins, 3 could not be read**, with no crash, and Live stayed responsive throughout. Load plugin… showed vendors, the FabFilter list and search (`shaper` → ShaperBox 3) all working.
- User asked to remove instruments from the list. **Load plugin… now offers effects only** (plugins not flagged as instruments; 99 of 669 here). They are still scanned and saved; Settings says how many are not shown. Unit tests 36/171 pass.
- **Live check of effects only: pass.** Settings showed 570 effects (99 instruments not shown, 3 could not be read); Sylenth1 and HALion no longer appear in Load plugin…; Pro-Q loaded from search as a third slot and was removed again. **The new plugin UI (gear, Settings › Rescan, vendor list with search, effects only) is verified in Live 12.4.17.**
- **Chain list scrolls:** with many plugins (10 in the user's test) rows were squeezed as the window ran out of room. Rows now keep a fixed height inside a scrolling list; a vertical scroll bar shows only when needed, the list jumps to a newly added plugin, and dragging a row to the list's edge scrolls it. Checked in Live: pass.
- **Minimum window size 640 × 220:** the PDC window could be resized to a sliver. Checked in Live: it stops at a usable size. Pass.
- **Published.** Private GitLab project [akadmin/PDC-VST](https://gitlab-ce.lan/akadmin/PDC-VST) and public GitHub repo [DazzF/PDC-VST](https://github.com/DazzF/PDC-VST), MIT licence for PDC's own code (README notes JUCE's AGPLv3/commercial terms for built binaries). Before the first push the history was rewritten once so commits carry the GitHub noreply address instead of a personal email; commit ids changed. `origin` fetches from GitLab and pushes to both, so one `git push` updates both repos.

## 2026-12-20

- **Release v0.1.0** on GitHub: `PDC-0.1.0-Windows-x64.zip` (the `PDC.vst3` bundle with PDCScanner, install notes, and licences: AGPLv3 for the binary as it includes JUCE, MIT for PDC's source, JUCE's and the VST3 SDK's licences). Built from the source at tag v0.1.0. README gains an Install section. macOS not released.

## 2026-12-21

- **macOS build** on the user's Mac (macOS 27.3, Apple Silicon, Xcode 27.3), driven over SSH. Xcode's first-launch setup is not finished there, which breaks CMake's Xcode generator, so it builds with **CMake + Ninja** (Homebrew). Universal binary (arm64 + x86_64), no warnings, unit tests 37/175 pass.
- **Signing fix:** copying PDCScanner.app into `Contents/Helpers` after linking broke the bundle's ad-hoc signature, which Apple Silicon refuses to load. The build now re-signs the helper and then the bundle (`PDC_CODESIGN_IDENTITY`, default `-`); `codesign --verify` passes.
- **Helper scan on the Mac:** 527 plugins, 0 failed, 52 s, no helper processes left over. Installed to `~/Library/Audio/Plug-Ins/VST3/PDC.vst3`.
- **Sets from another computer:** a set saved on Windows records plugin file paths that do not exist on the Mac. If a saved plugin cannot be created from its path, PDC now finds it in the scanned list by format and VST3 ID (else name and vendor). Pro-MB and ShaperBox 3 have the same IDs on both platforms.
- **Mac Live step 1 pass:** PDC appears in Live 12 under Plug-Ins › OTG and its window opens.
- **Mac Live step 2 pass:** Settings showed "Not scanned yet"; Rescan in Live found the expected counts (about 527 plugins as effects plus instruments not shown, none or almost none unreadable), and Live stayed responsive.
