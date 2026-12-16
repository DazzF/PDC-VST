# Prior art: do existing plugin chainers compensate sidechain and song position per hosted plugin?

Dec 16, 2026 · answers open question 2 in the [problem statement](../problem-statement.md)

## Question

Do Blue Cat's PatchWork or DDMF Metaplugin already do what this project proposes? Specifically, for a plugin placed after a latent plugin inside the chainer:

1. Is its **sidechain input** delayed by the latency of the plugins ahead of it?
2. Is its **song position** (playhead) shifted back by that latency?
3. Is its **MIDI input** delayed by that latency?

Blue Cat's Connector, which passes audio between plugin instances, was reviewed for the v2 Sender design.

## Short answer

**Neither product documents per-plugin sidechain delay or song position shift. PatchWork documents the opposite for the sidechain.** The project's core idea is not covered by existing tools, as far as their documentation shows. Metaplugin's graph-wide delay compensation *might* align a sidechain wired into a later plugin, which needs a hands-on test.

| Capability | PatchWork | Metaplugin | This project |
| --- | --- | --- | --- |
| Total latency reported to host | Yes, re-read before every buffer | Yes, dynamically; manual override ("Set PDC") | Yes |
| Parallel chains aligned to each other | Yes | Yes (graph PDC, single output unit only) | n/a in v1 (series only) |
| Sidechain delayed per hosted plugin | **No: "distributed dry to all plug-ins"** | Not documented; possibly via graph PDC (untested) | Yes |
| Song position shifted per hosted plugin | Not documented (v2.75 "improved synchronization… with latency", mechanism unknown) | Not documented; only passes BPM, with a BPM ratio | Yes |
| MIDI into hosted plugins delayed for latency | Not documented; internal MIDI is causal, no latency | Not documented | Yes |
| Inter-track audio | No (external sidechain only) | SendIt (legacy, no documented latency handling) | v2 Sender |

## Findings

### Blue Cat's PatchWork

Sources: user manual (fetched PDF), product page version history (v2.79), Blue Cat staff replies on KVR.

- **Sidechain is fed undelayed.** The manual's "External Side Chain and Aux Outputs" section states the default plainly: the external sidechain input "is distributed dry to all plug-ins with a side chain input". In the reference case, ShaperBox 3 after Pro-MB inside PatchWork would get the kick *X* ms early, which is the same fault as in Live.
- **Latency compensation is for parallel paths and the end of chains.** The manual's "Latency Compensation" section covers keeping parallel chains in sync and reporting latency to the host. Where plugins process only some channels (sidechain, aux, custom I/O mapping), the unprocessed channels are compensated "only at the end of each processing chain (pre, parallel chains or post)". The sidechain is not compensated at each slot.
- **Custom I/O routing** can re-route or process the sidechain per plugin, so a user could insert a delay plugin by hand. That has the same drawbacks as Live's Track Delay: it is manual and breaks when latency changes.
- **Transport.** Version 2.75 notes "improved synchronization of hosted plug-ins to host transport when using plug-ins with latency". The mechanism is not described. It may mean the whole chain's position is offset, or something narrower. **Worth a hands-on test:** ShaperBox in tempo-sync mode after Pro-MB inside PatchWork, recorded against a click.
- **MIDI.** Plugins inside can send MIDI to later plugins only, which the manual says ensures "perfect synchronization… without latency". Host MIDI delay for latency is not documented. Staff were unsure whether Logic handles MIDI delay for latent synths (KVR, 2019).
- **Latency tracking.** Staff say PatchWork re-reads hosted latency before every buffer and reports the total to the host (KVR, 2016). The changelog fixes "latencies of more than 1024 samples" not being fully compensated (v2.75) and hosts not picking up latency changes (v2.52). Our tool will face the same edge cases.

### DDMF Metaplugin

Sources: Metaplugin manual v4.3.6 (fetched PDF), Sound On Sound review of v3 (2020), KVR thread (2017), Steinberg forum (2023), DDMF product page.

- **Graph with full PDC.** The manual says you "can build a graph of plugins with different latencies without having to worry about timing issues", with the total reported to the host dynamically. The caveat: with more than one Audio Output unit, "the PDC algorithm will not work".
- **Sidechain pins.** Up to two sidechain inputs into Metaplugin, wired to any hosted plugin's sidechain pins. The manual does not say whether a sidechain wire into a plugin after a latent one is delayed. A graph PDC that aligns all inputs of each node (as JUCE's `AudioProcessorGraph` is believed to do) *would* delay it. **This is the most important thing to test:** if Metaplugin aligns sidechain pins, it already solves the sidechain half of the reference case.
- **Transport.** The manual only says Metaplugin "reads the beats per minutes (BPM) from the host and transmits it", with an optional BPM ratio. Nothing about shifting song position for latency, so the tempo-sync half of the reference case is very likely unsolved.
- **MIDI.** Host MIDI enters through a MIDI Input node and can be wired to any plugin. MIDI delay for latency is not documented.
- **SendIt** sends audio between tracks on up to 64 channels. The manual calls it "somewhat of a legacy tool". It has no documented latency handling. A forum user pointed out that Metaplugin "can't know" about latency outside itself between sender and receiver (Steinberg forum, 2023), which is the problem the v2 Sender's timestamps are designed to solve.

### Blue Cat's Connector (for v2 Sender)

Sources: Gearspace and KVR launch threads, manual summary on manuals.plus, press coverage. No official technical documentation on timing was found.

- Users report Connector adds about **one buffer** of delay per hop and does "nothing special" for latency compensation. Blue Cat claims down to 0 samples within one application. A 1-sample reception delay was fixed in 1.1.
- The manual says it is for **real-time streaming only**; offline bounces may not work.
- Takeaway for v2: Connector shows that a shared-buffer, one-buffer-behind design is practical in a single process. It also shows the gap this project fills: no timestamps, no latency reporting, and no offline render support. Our design adds a fixed margin reported as latency plus song-position stamps (see "Version 2: sender plugin").

## Related evidence that the problem is real and general

- Nota DAW issue #667 describes the same fault: a tempo-synced device after a latent device "runs L samples early", and proposes giving each device "the block position minus the latency of earlier devices". This is our design step 5.
- An Ableton forum thread distinguishes BPM sync, which is fine, from plugins that read the play position, which run early. Its workaround is a manual LFO offset.
- OxyWave offers manual retrigger latency compensation "to overcome your DAW's PDC shortcomings".

## Implications for the design

1. **The project fills a real gap.** No reviewed product documents per-plugin song position shift, and PatchWork documents the opposite for the sidechain.
2. **Check JUCE `AudioProcessorGraph` before writing our own chain loop.** If it aligns all inputs of each node, wiring the sidechain input to each hosted plugin's sidechain bus would give the sidechain delay for free. A per-node `AudioPlayHead` wrapper would add the position shift. Confirm in JUCE source and with a unit test before relying on it.
3. **Latency edge cases to design for:** latency changes while stopped or during project load, latencies above 1024 samples, and hosts that need re-activation to pick up a new latency (Live's behaviour to be measured).

## Follow-up tests

These need a machine with Live 12 and licences; see [test plans](../test-plans/README.md).

- [ ] **Metaplugin sidechain:** Pro-MB (lookahead) → ShaperBox 3 in sidechain mode, kick on Metaplugin's sidechain pin. Measure duck onset against the bass.
- [ ] **PatchWork transport:** the same chain inside PatchWork, ShaperBox in tempo-sync mode. Measure shape onset against the grid, to see what v2.75's "improved synchronization" does.
- [ ] **PatchWork sidechain** (control): confirm the documented dry distribution produces an early duck of exactly *X* ms.

## Sources

- [Blue Cat's PatchWork product page and version history](https://www.bluecataudio.com/Products/Product_PatchWork/)
- [Blue Cat's PatchWork user manual (PDF)](https://d1aeri3ty3izns.cloudfront.net/media/86/869799/download_869799.pdf)
- [KVR: "Patchwork - no latency compensation" (Blue Cat staff replies)](https://www.kvraudio.com/forum/viewtopic.php?t=465021)
- [KVR: PatchWork 1.7, external sidechain](https://www.kvraudio.com/forum/viewtopic.php?f=6&t=435141&start=30)
- [DDMF Metaplugin product page](https://ddmf.eu/metaplugin-chainer-vst-au-rtas-aax-wrapper/)
- [DDMF Metaplugin manual (PDF)](https://ddmf.eu/pdfmanuals/MetapluginManual.pdf)
- [Sound On Sound: DDMF Metaplugin 3 review](https://www.soundonsound.com/reviews/ddmf-metaplugin-3)
- [KVR: DDMF Metaplugin v3 thread](https://www.kvraudio.com/forum/viewtopic.php?t=487886&start=15)
- [Steinberg forum: Metaplugin and SendIt sidechain discussion](https://forums.steinberg.net/t/spectral-demasking-between-tracks-on-wavelab-11-any-trick-to-do-that/855362)
- [Gearspace: Blue Cat's Connector thread](https://gearspace.com/threads/new-plug-in-blue-cats-connector.1371302/)
- [KVR: Blue Cat's Connector thread](https://www.kvraudio.com/forum/viewtopic.php?start=150&t=576596)
- [Blue Cat's Connector manual summary](https://manuals.plus/blue-cat-audio/536094-blue-cats-connector-audio-midi-streaming-plugin-manual)
- [Nota issue #667: tempo-synced devices after a latent device drift](https://github.com/nota-daw/nota/issues/667)
- [Ableton forum: Sync Latency Compensation DISASTER](https://forum.ableton.com/viewtopic.php?t=238178)
- [OxyWave](https://oxydsp.com/products/oxywave)
