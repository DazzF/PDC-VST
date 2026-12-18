# Problem statement: latency-induced timing offset in Ableton Live

Dec 16, 2026 · @Darren

## Summary

In Ableton Live 12, a device that reports latency (for example FabFilter Pro-MB with lookahead) shifts the timing of any time-dependent effect placed after it on the same track. Volume shapers such as Cableguys ShaperBox 3 then duck early by exactly the upstream latency, whether they follow the host clock or an audio sidechain trigger. Live gives producers no way to see the offset or correct it in place, so they rearrange chains, give up lookahead or nudge by ear. A tool is needed that detects the offset, measures it and corrects it without changing the intended processing order. The proposed tool is a VST3 host plugin for Windows and macOS. It hosts the chain itself and feeds each hosted plugin a sidechain and song position delayed to match the latency ahead of it.

## Background

Live's delay compensation keeps tracks aligned *with each other*. It finds the track with the most total latency and delays every other track to match, adjusting audio, automation and modulation ([Ableton: Delay Compensation FAQ](https://help.ableton.com/hc/en-us/articles/209072409)).

It does not align signals *inside* a device chain. Two gaps follow:

- **Transport position.** A plugin after a latent device still receives the unshifted song position, so anything locked to the beat grid runs early.
- **Sidechain input.** A sidechain arriving from another track is not delayed to match latency added earlier in the receiving track's own chain.

The tempo-sync gap has been raised on the Ableton forum for years and is reported as still present in Live 12 ([Ableton forum: Sync Latency Compensation DISASTER](https://forum.ableton.com/viewtopic.php?p=1824597)). Cableguys attributes the resulting ShaperBox timing faults to host delay compensation rather than to the plugin ([Cableguys support](https://www.cableguys.com/support/audio-automation-midi-and-timing)). The sidechain behaviour is an observation from this project and still needs a controlled test.

> **Update 2026-12-16 (TP-01):** controlled tests confirm the tempo-sync fault exactly: ShaperBox ducks early by the full latency ahead of it (−960 samples for Pro-MB at 20 ms lookahead, −4032 in linear phase). The audio sidechain fault did **not** reproduce: with the kick on Live's sidechain (Post FX), Live delayed the sidechain to match Pro-MB's latency and the duck timing was the same with or without Pro-MB. MIDI triggers sent with MIDI To were also delayed correctly. **Only the song position is not compensated.** The "MIDI triggers" constraint below ("Live passes MIDI with the transport time") is therefore wrong for devices placed directly on a track. See the [TP-01 run log](test-plans/runs/TP-01-2026-12-16.md).

## Problem detail

The reference case is a bass track in a jackin' house project, ducked against the kick. The chain is audio → Pro-MB (lookahead on, reporting *X* ms) → ShaperBox 3 (volume shaping). The duck lands audibly early in both trigger modes.

| Failure mode | What ShaperBox uses for timing | What it actually receives | Result |
| --- | --- | --- | --- |
| Tempo-synced shape | Host song position | Grid position not shifted for Pro-MB's *X* ms | Shape runs *X* ms ahead of the bass |
| Audio sidechain trigger | Kick from the kick track | Kick not delayed for Pro-MB's *X* ms on the bass track | Duck fires *X* ms before the matching bass |

Switching to the audio sidechain trigger, the usual advice for the first mode, did not fix the offset here. The error is constant for a given chain and equals the sum of latencies reported by devices ahead of the shaper. It changes whenever a plugin setting such as lookahead or phase mode changes.

## Impact

The offset damages the groove, which in dance music is the product. A few milliseconds of early ducking softens the kick–bass pocket, smears transients and changes the perceived swing.

- **Who is affected:** Live users who put time-dependent processors after latent ones. That covers sidechain ducking, gating, trance gates, tempo-synced filters, LFO-driven effects and beat-repeat-style devices.
- **Why it persists:** the error is silent. Nothing in Live shows that a downstream device is out of step, so producers blame the plugin, the mix or their ears.
- **Cost:** time lost diagnosing, plus creative compromise. Producers reorder chains against their intent, turn off lookahead or linear-phase modes, or hand-tune track delays that break on the next settings change.

## Current workarounds

Every known workaround trades sound or workflow for timing.

| Workaround | How it helps | Limitation |
| --- | --- | --- |
| Put the shaper before latent devices | No latency ahead of it, so it stays in time | Changes the processing order and the sound; not always acceptable |
| Set latent devices to zero latency | Removes the offset at source | Loses lookahead and linear-phase quality |
| Audio or MIDI trigger instead of host sync | Fixes the tempo-sync mode | Did not fix the sidechain case here; MIDI triggers are also reported to drift |
| Track Delay or a manual delay plugin | Can line signals up | Manual, done by ear, breaks when any latency changes |
| Per-plugin offset control (e.g. LFOTool) | Shifts the shape by hand | Not in every plugin; still manual and static |

## Proposed design

The tool is a VST3 plugin that hosts other plugins in series and controls their timing. As their host, it knows each hosted plugin's reported latency exactly, so nothing has to be measured.

1. Place the host plugin first on the track and load Pro-MB, then ShaperBox 3, inside it.
2. Route the kick into the host's VST3 sidechain input with Live's sidechain selector, and/or send MIDI trigger notes from a MIDI track to the host with Live's MIDI To routing.
3. The host runs the audio through the hosted plugins in order.
4. For each hosted plugin, the host delays that plugin's sidechain copy and its MIDI trigger notes by the total latency of the plugins before it.
5. The host gives each hosted plugin a song position moved back by the same amount, so tempo-synced shapes line up.
6. The host reports the chain's total latency to Live, so Live keeps the other tracks in step.

| Hosted plugin (in order) | Latency ahead of it | Sidechain delay | Song position offset |
| --- | --- | --- | --- |
| Pro-MB | 0 ms | 0 ms | 0 ms |
| ShaperBox 3 | *X* ms (Pro-MB) | *X* ms | −*X* ms |

## Goals and non-goals

The tool's job is to keep time-dependent processing in step with the audio it processes, wherever it sits in the hosted chain.

**Goals**

1. Host a chain of VST3 plugins in series inside one plugin.
2. Feed each hosted plugin a sidechain delayed by the total latency of the plugins before it.
3. Accept MIDI trigger notes as an alternative or addition to the audio sidechain, and route them to chosen hosted plugins, delayed by the same latency as the sidechain.
4. Give each hosted plugin a song position shifted by that same latency.
5. Recalculate the delays and report a new total latency to Live whenever a hosted plugin's latency changes, such as when lookahead is toggled.
6. Show the latency, sidechain delay and song position offset for each hosted plugin.

**Non-goals**

- Correcting latency from devices outside the host, earlier in Live's chain.
- Replacing Live's own delay compensation between tracks, which already works.
- Fixing hosted plugins' internal timing bugs that are unrelated to latency.
- Live performance with near-zero monitoring latency, at least in the first version.

## Requirements and success measures

The tool succeeds when the reference case ducks on time with Pro-MB's lookahead on and the chain order unchanged.

| Requirement | Success measure |
| --- | --- |
| Hosts VST3 plugins in series | Pro-MB and ShaperBox 3 load with their editors, presets and automation working |
| Reads hosted plugins' latency | Matches the latency each plugin reports in a standalone host |
| Delays the sidechain per hosted plugin | Duck onset aligns with the bass to within 1 sample in the reference case |
| Shifts song position per hosted plugin | ShaperBox's tempo-synced shape aligns with the grid after Pro-MB |
| Tracks latency changes | New delays and total latency take effect within one audio buffer of the change |
| Reports total latency to Live | Live's title-bar latency for the host equals the sum of hosted latencies |
| Saves and recalls state | Reopening a Live Set restores every hosted plugin's settings |
| Ships as VST3 for Windows and macOS | Runs in Live 12 on Windows 10/11 (x64) and macOS (Apple silicon and Intel) with identical timing |
| Survives a hosted plugin crash | Optional for v1: a failing plugin is bypassed without taking Live down |
| Accepts and delays MIDI triggers per hosted plugin | A MIDI-triggered ShaperBox 3 duck after Pro-MB aligns with the bass to within 1 sample; MIDI routing to each hosted plugin is selectable |

## User interface and host profiles

The plugin detects which DAW it runs in and loads a host profile, so its guidance, wording and defaults match what the user already knows. Controls and features are the same in every DAW; the chain direction and the profile's guidance change to match the host.

**Host detection**

- VST3 hosts report their name through `IHostApplication::getName()`; JUCE's `PluginHostType` wraps this with checks such as `isAbletonLive()`, `isBitwigStudio()`, `isReaper()`, `isLogic()` and `isCubase()`.
- The host version is read from the host application's file metadata where possible.
- Detection can fail inside wrappers, sandboxes or the Rosetta bridge, so a neutral profile is the fallback and users can choose a profile manually.

**What a host profile contains**

| Layer | Example for Ableton Live | Priority |
| --- | --- | --- |
| Setup assistant | Routing steps and a small diagram: "Sidechain → Audio From: Kick", "MIDI To: this track → host" | v1 |
| Terminology | "Device", "Audio From", "Return track" (Cubase: "Insert", "Side-chain input") | v1 |
| Defaults and warnings | "Place this first on the track"; explains Live's song-position gap | v1 |
| Known compensation behaviour | Which offsets the host already corrects, so unneeded features are hidden there | v1 for Live, others as tested |
| Theme palette | Colours and density in the spirit of the DAW, with light and dark variants | v2 |
| Chain layout | Horizontal rack, plugins left to right, like Live's device chain (Bitwig the same; Cubase, FL Studio, Logic, Reaper and Studio One vertical, top to bottom) | v1 |

**Design rules**

- Same controls and features in every DAW, so users learn the plugin once and the manual has a single source. The chain direction (horizontal or vertical) follows the host profile; the rest of the layout stays fixed.
- Themes evoke each DAW's style without copying its interface or bundling its fonts, to avoid trademark and font-licensing problems.
- The plugin cannot read the user's chosen Live theme, so light and dark variants and a manual override are provided.
- The plugin respects the host's display scale, including Live's zoom setting and Windows high-DPI scaling.
- Profiles are data files, not code, so a DAW can be added or wording fixed without rebuilding the plugin.

**Rack behaviour**

- Each hosted plugin appears as a slot showing its name, latency, sidechain delay and song position offset, with a bypass switch and a button that opens the plugin's own window.
- Slots are reordered by dragging; the host recalculates delays and reported latency after every reorder.
- One slot component serves both directions, stacked horizontally or vertically, so there is a single interface to build, document and support.

**Interface requirements**

| Requirement | Success measure |
| --- | --- |
| Detects the host | Correct profile loads in Live 12, Bitwig, Reaper, Cubase, Logic (AU) and FL Studio |
| Falls back safely | Unknown or wrapped hosts load the neutral profile with no errors |
| Guides first-time setup | A new Live user routes sidechain or MIDI correctly from the setup assistant alone |
| Allows manual override | Profile and theme can be chosen in settings and are saved with the plugin's state |
| Scales cleanly | Sharp at 100–200% scale on macOS Retina and Windows high-DPI displays |
| Matches the host's chain direction | Chain shows left to right in Live and Bitwig and top to bottom in other DAWs; drag-to-reorder works in both; direction can be overridden in settings |

## Version 2: sender plugin

Version 2 adds a Sender mode so that any number of tracks can feed triggers to the host, working around Live's single sidechain input. Version 1 ships with the audio sidechain and MIDI triggers only.

**How it works**

1. **Sender instances.** A Sender goes on each trigger track (kick, snare, hats). It passes audio through unchanged and copies each block into a shared buffer under a user-set name, such as "Kick".
2. **Shared registry.** Plugin instances loaded by Live share one process, so a process-wide registry holds one lock-free single-writer, single-reader ring buffer per Sender. No networking or locks are needed.
3. **Receiver in the host.** The host lists active Senders, and any Sender can feed any hosted plugin's sidechain.

Sender and Host ship as one binary with two modes, so versions always match and the registry is shared.

**Timing**

Live does not compensate audio passed between plugins, so the host owns the timing.

- Live processes tracks in parallel, so in a given block the host may run before a Sender has written its audio.
- Each Sender stamps its blocks with the song position in samples. The host reads a fixed safety margin behind (for example 1,024 samples) and matches blocks by stamp.
- The host adds that margin to the latency it reports, so Live delays everything else to match. Timing stays exact; only total delay grows.
- Each hosted plugin still receives the Sender audio delayed by the latency ahead of it inside the host.
- A calibration mode sends a test click from the Sender at a known position, measures where it arrives and stores the result as a trim. A manual trim stays available.

**Edge cases**

| Situation | What happens | Handling |
| --- | --- | --- |
| Transport stopped | No song position to stamp with | First-in, first-out order with the same fixed delay |
| Export or freeze (offline render) | Faster than real time, ordering less predictable | Larger safety margin during offline render; flag missing blocks |
| Sender deleted or bypassed | Source disappears | Output silence and show "source missing" in the host |
| Sender on a track with latent plugins | Its audio is already late | Place Senders first on their tracks, or let calibration absorb it |
| Plugin in a separate process (Rosetta bridge on Mac, or a sandbox) | Static memory is not shared | Fall back to OS shared memory, or warn the user |
| Live Set saved and reopened | Routing must survive | Store Sender names in each instance's state and re-link by name on load |

**Version 2 requirements**

| Requirement | Success measure |
| --- | --- |
| Routes any Sender to any hosted plugin | At least 8 named Senders selectable per hosted plugin |
| Keeps Sender audio in time | After calibration, duck onset aligns within 1 sample in real-time playback and export |
| Handles missing data safely | No clicks or crashes when a Sender is removed, bypassed or late |
| Restores routing | Reopening a Live Set re-links every Sender by name |

Blue Cat Audio's Connector already passes audio between plugin instances; its handling of latency and ordering should be reviewed first.

## Constraints, risks and open questions

The main constraint is that the host can only correct timing inside itself.

- **Position on the track.** A latent device placed before the host in Live's chain brings the original problem back. The host must sit first, or offer a manual offset for anything upstream.
- **Sidechain support in hosted plugins.** Each hosted plugin that needs a trigger must expose an external sidechain input. Pro-MB and ShaperBox 3 both do; others may not.
- **Latency-change glitches.** When the total latency changes, Live re-compensates the set, which can cause a brief dropout.
- **Hosting workload.** Plugin scanning, editor windows, state saving and crash handling make up most of the build. JUCE covers much of this.
- **Copy protection.** Most commercial plugins load in any VST3 host, but each licensing scheme should be tested inside this one.
- **MIDI triggers.** The host must declare a MIDI input so Live lists it under MIDI To. Live passes MIDI with the transport time, not the delayed audio time, so the host must shift each note's timing per hosted plugin, as it does for the sidechain. MIDI also offers a way round Live's single sidechain input, since several trigger tracks can each send different notes.

**Plugin format.** VST3 is the target, since Steinberg no longer licenses new VST2 development. One cross-platform codebase (for example JUCE) should build a universal macOS binary and a Windows x64 binary, with code signing and notarisation on macOS. An AU build would add Logic support at little extra cost.

**Prior art.** Blue Cat Audio PatchWork and DDMF Metaplugin already host plugins inside a plugin. Check how they handle sidechain delay and song position before building.

**Open questions**

- [x] Confirm that Live 12 aligns an incoming sidechain with the input of the first device on the receiving track. Yes, and more: TP-01 showed Live aligns it with *any* device on the track, including one after a latent device. TP-02 confirmed the limits hold: latency on the sending track (Post or Pre FX tap), after the receiver, or on an unrelated track never moved the sidechain.
- [x] Do PatchWork or Metaplugin already compensate sidechain and song position per hosted plugin? Not as documented: PatchWork feeds the sidechain dry to every plugin, and neither documents a song position shift. Metaplugin's sidechain pins still need a hands-on test. See [prior-art research](research/2026-12-16-prior-art-plugin-chainers.md).
- [x] How do ShaperBox 3 and Pro-MB handle a shifted song position, including negative positions at the start of playback? Correctly (TP-04, 2026-12-18): ShaperBox 3 ducks on the grid at negative positions, after loop wraps and with a 1-bar cycle; Pro-MB does not use song position.
- [x] Confirm that Live 12 sends MIDI from another track to an audio-effect VST3 via MIDI To, and that ShaperBox 3 accepts MIDI triggers when hosted. Yes (TP-03, 2026-12-17): PDC Host is offered under MIDI To, and hosted ShaperBox triggers exactly as on a plain track, including behind Pro-MB.
- [ ] Should it also ship as AU for Logic?
- [ ] Does Live 12 report song position the same way on every track when tracks carry different compensation delays? This decides how much the Sender calibration must correct.
