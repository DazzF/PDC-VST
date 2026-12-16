# JUCE `AudioProcessorGraph`: what it compensates per node

Dec 16, 2026 · follows up "Implications for the design" in [prior-art research](2026-12-16-prior-art-plugin-chainers.md)

## Question

If the host builds its chain on JUCE's `AudioProcessorGraph`, which of the three per-plugin corrections in the design does JUCE already do?

1. Sidechain delayed by the latency ahead of each hosted plugin (design step 4, goal 2)
2. MIDI triggers delayed by the same amount (goal 3)
3. Song position shifted back by the same amount (design step 5, goal 4)

Source read: local JUCE **8.0.13**, `modules/juce_audio_processors_headless/processors/juce_AudioProcessorGraph.cpp`, and the VST3 hosting code in `juce_VST3PluginFormatImpl.h`. Line numbers below refer to that version.

## Short answer

| Correction | Done by the graph? | Evidence |
| --- | --- | --- |
| Sidechain delay per node | **Yes**, automatically | Per-input delay lines; JUCE unit test covers this exact case |
| MIDI delay per node | **No** | MIDI buffers are routed, never delayed |
| Song position shift per node | **No** | Every node receives the graph's own playhead unchanged |
| Total latency reported to the host | Yes, on rebuild | `owner->setLatencySamples (sequence->getLatencySamples())` |
| Rebuild when a hosted latency changes | **No**, must be triggered | No listener; the graph rebuilds only on topology change or `rebuild()` |

The graph gives us the sidechain half of the reference case. We have to add the MIDI delay, the song position shift and latency-change handling ourselves, in a thin wrapper around each hosted plugin.

## Findings

### Sidechain: aligned at every node

The render-sequence builder keeps a running delay per node: `delays[node] = maxInputLatency + processor.getLatencySamples()` (lines 1460–1461). For each node, `maxInputLatency` is the largest delay among the nodes feeding it (`getInputLatencyForNode`, lines 1094–1100). For every input channel whose source has less delay than that maximum, the builder inserts a `DelayChannelOp` of `maxLatency - nodeDelay` samples (lines 1196–1215, 1236–1239, 1264–1267, 1280–1292). It copies the buffer first if another node still needs the undelayed signal.

So if the graph's sidechain input channels are wired straight to ShaperBox 3's sidechain bus, and its main input comes through Pro-MB (latency *X*), the sidechain is delayed by *X*. JUCE's own unit test, "When a delayed channel is used as an input to multiple nodes, the delay is applied appropriately for each node" (line 2387), checks this topology: an input channel feeds node B directly while B's other input comes through latent node A, and the impulse arrives in step.

The delay is per input, so each slot gets the right amount no matter how many latent plugins come before it.

### MIDI: not delayed

`findBufferForInputMidiChannel` (from line 1308) only picks, copies or merges MIDI buffers. There is no MIDI equivalent of `DelayChannelOp`. A MIDI connection from the graph's MIDI input node reaches every hosted plugin with transport timing, not delayed audio timing, which is the gap the problem statement describes for Live.

### Song position: the same for every node

Each node's process op calls `processor.setPlayHead (c.audioPlayHead)` before processing (line 874), passing the graph's own playhead unchanged. A hosted VST3 builds its `ProcessContext` from `getPlayHead()` every block (`updateTimingInformation`, line 3340 of `juce_VST3PluginFormatImpl.h`). It copies `projectTimeSamples`, tempo, loop points, time signature, `projectTimeMusic` (ppq) and bar position. No shift is applied anywhere.

Because the graph calls `setPlayHead` on the node's processor every block, a playhead set from outside on a hosted plugin would be overwritten. The shift has to live inside a wrapper processor that is the graph node and owns the hosted plugin.

One more caveat: if the host block is larger than the graph's prepared size, the graph splits it into chunks. The comment at lines 547–549 notes the playhead is then "invalid for all but the first chunk". The wrapper should add the chunk's sample offset, or the graph should always be prepared for the host's maximum block size.

### Latency changes: manual rebuild

The graph stores each node's latency in its build signature (`NodeAttributes`, lines 1599–1645) and only rebuilds on topology changes or a call to `rebuild()` (lines 1952–1990). When a hosted VST3 signals `kLatencyChanged`, JUCE calls `setLatencySamples` on the plugin instance (line 3534 of `juce_VST3PluginFormatImpl.h`), and listeners get `audioProcessorChanged` with `latencyChanged`. The graph itself does not listen. Our host must listen and call `graph.rebuild()`.

A rebuild creates a new render sequence with **new, zeroed delay lines**. The sidechain will be silent for up to *X* samples after a latency change. That should be inaudible next to the re-compensation dropout Live causes anyway (problem statement, "Latency-change glitches"), but it should be confirmed by test. A rebuild also runs on the message thread, so the "within one audio buffer" success measure applies to the audio after the rebuild, not to the moment of the change.

## Design consequences

Build the v1 chain on `AudioProcessorGraph`, with each hosted plugin wrapped in a **slot processor**:

- **Graph wiring.** Main audio runs through the slots in series. The graph's sidechain input channels go directly to each slot's sidechain bus, and the graph delays them. The graph's MIDI input goes directly to each slot whose MIDI routing is enabled.
- **Slot input offset.** For a series chain, this is the sum of the latencies of the slots before it. The host computes it whenever it rebuilds, because the graph's `delays` map is private.
- **Song position.** The slot gives the hosted plugin a playhead wrapper. It shifts `timeInSamples` and `timeInSeconds` back by the offset, shifts `ppqPosition` back by `offset × bpm / (60 × sampleRate)`, recomputes `ppqPositionOfLastBarStart` when the shift crosses a bar line, and passes the rest through. Negative positions at playback start are open question 3.
- **MIDI.** The slot delays its incoming `MidiBuffer` by the offset using a small queue that carries events across block boundaries.
- **Latency.** The slot reports the hosted plugin's latency as its own. The host listens for `latencyChanged` on every slot and calls `graph.rebuild()`. The graph then reports the new total to Live.
- **Bypass.** A bypassed slot must keep delaying by its latency, or report zero and trigger a rebuild. PatchWork's staff raised the same point.

This keeps the custom DSP to two small parts, a shifted playhead and a MIDI delay queue, both easy to unit test offline with an impulse and a fake playhead.

## Follow-up

- [ ] Unit test: graph with a latent stub, then a stub that records its sidechain input. Confirm the impulse arrives in step at several latencies and block sizes, including blocks smaller than the latency.
- [ ] Unit test: slot playhead shift across a bar line, a loop point and the start of playback.
- [ ] Unit test: MIDI delay queue across block boundaries, including an offset longer than one block.
- [ ] Check that hosted Pro-MB and ShaperBox 3 expose their sidechain as a second input bus that JUCE can enable.
- [ ] Record the slot-wrapper decision as an ADR in `docs/decisions/`.
