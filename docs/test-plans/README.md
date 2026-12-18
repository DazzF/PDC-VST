# Test plans

Hands-on tests in Live 12 with real plugins. All use the same [measurement method](method.md): sample-accurate test signals from `tools/make_test_signals.py`, an export from 1.1.1, and `tools/measure_offsets.py` to report each event's offset from the beat grid in samples.

| Plan | Answers | Needs PDC Host |
| --- | --- | --- |
| [TP-01](TP-01-reproduce-offset-in-live.md) Reproduce the offset without the host | Confirms the problem statement (tempo sync, audio sidechain, MIDI trigger). **Complete:** only tempo sync fails | No |
| [TP-02](TP-02-live-sidechain-alignment.md) Live aligns a sidechain with the first device | Open question 1. **Complete, pass:** latency on sender, receiver, tap point or elsewhere never moved it | No |
| [TP-03](TP-03-midi-to-audio-effect.md) MIDI To an audio-effect VST3; ShaperBox MIDI trigger when hosted | Open question 4. **Complete, pass** | Yes |
| [TP-04](TP-04-shifted-song-position.md) Shifted and negative song position | Open question 3. **Complete, pass** | Yes |
| [TP-05](TP-05-song-position-across-tracks.md) Song position across tracks with different compensation | Open question 6 | No |
| [TP-06](TP-06-reference-case-with-host.md) Reference case with PDC Host | v1 success measures. **Complete: all 12 pass** | Yes |
| [TP-07](TP-07-prior-art-chainers.md) Metaplugin and PatchWork | [Prior art](../research/2026-12-16-prior-art-plugin-chainers.md) follow-ups | No (needs the chainers) |

Suggested order: TP-01 and TP-02 first (no build needed, and they confirm the premise), then TP-03, TP-04 and TP-06 with the host, then TP-05 before starting v2.

Exports go in `results/` (ignored by git). Each session gets a run log in [runs/](runs/) with the environment, exact settings, every result and what was learned, and a line in the [project journal](../journal.md). Copy summary rows into the plan's results table.

| Session | Plan | Log |
| --- | --- | --- |
| 2026-12-16 #1 | TP-01 | [runs/TP-01-2026-12-16.md](runs/TP-01-2026-12-16.md) |
| 2026-12-16 #1 | TP-02 | [runs/TP-02-2026-12-16.md](runs/TP-02-2026-12-16.md) |
| 2026-12-16 #1 | TP-03 | [runs/TP-03-2026-12-16.md](runs/TP-03-2026-12-16.md) |
| 2026-12-17 #1 | TP-04 | [runs/TP-04-2026-12-17.md](runs/TP-04-2026-12-17.md) |
| 2026-12-18 #1 | TP-06 | [runs/TP-06-2026-12-18.md](runs/TP-06-2026-12-18.md) |
