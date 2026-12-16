# 0001: Build the chain on JUCE `AudioProcessorGraph` with a slot wrapper per hosted plugin

Status: accepted · Dec 16, 2026

## Context

The host must give each hosted plugin three things, each delayed by the total latency of the plugins before it: a sidechain, MIDI trigger notes and a song position (goals 2–4 in the [problem statement](../problem-statement.md)). It must also rebuild those delays and report a new total latency when any hosted latency changes (goal 5).

[Research on JUCE 8.0.13](../research/2026-12-16-juce-audioprocessorgraph-latency.md) found that `AudioProcessorGraph`:

- already delays every input of every node to match the latency ahead of it, so a sidechain wired from the graph input straight to each plugin arrives in step;
- does not delay MIDI;
- passes every node the same playhead and overwrites a node's playhead each block;
- reports total latency on rebuild, but does not rebuild when a node's latency changes.

The alternative is a hand-written series loop with our own delay lines for audio, sidechain and MIDI.

## Decision

1. The host's chain is an `AudioProcessorGraph` (`pdc::Chain`). Main audio runs through the slots in series. The graph's sidechain input channels and its MIDI input are wired straight to every slot. The graph aligns the sidechain.
2. Each hosted plugin sits inside a `pdc::SlotProcessor`, which is the graph node. The slot:
   - holds its **input offset**: the sum of the latencies of the slots before it. `Chain` sets this on every rebuild, because the graph's own per-node delays are private;
   - gives the hosted plugin a `pdc::ShiftedPlayHead`, which moves the position back by the input offset in samples, seconds and beats, and re-derives the last bar start;
   - passes its MIDI through a `pdc::MidiDelayQueue` set to the same offset;
   - reports the hosted plugin's latency as its own and forwards latency changes.
3. `Chain` listens for latency changes on every slot, rebuilds the graph on the message thread, recomputes the offsets and reports the new total to the host.
4. `ShiftedPlayHead` and `MidiDelayQueue` live in `src/common`, since the v2 Sender receiver will need them too. They have no dependency on hosting, so they can be unit tested on their own.

## Consequences

- The only custom timing code is the playhead shift and the MIDI delay. Both can be tested offline with fake playheads and impulses.
- A slot's input offset is valid only for a series chain. Parallel branches would need the graph's per-node delays, which means either a JUCE patch or computing them ourselves the same way the graph does. Parallel chains are not a v1 goal.
- A rebuild creates new, zeroed delay lines, so the sidechain is briefly silent after a latency change. This is accepted for v1, alongside Live's own re-compensation dropout, and will be measured.
- The graph splits blocks larger than its prepared size, and then only the first chunk gets a valid playhead. The host prepares the graph with the host's maximum block size to avoid this.
- A bypassed slot must keep delaying by its latency (JUCE's `processBlockBypassed` on a hosted plugin may not). The slot handles bypass itself: it skips the hosted plugin and runs main audio through its own delay line, exactly the hosted latency long. The chain's offsets and reported latency do not change, so bypassing never makes Live re-compensate.
- We depend on JUCE's private graph behaviour staying the same. The `Chain timing` tests in `tests/ChainTimingTests.cpp` pin it so a JUCE upgrade that changes it fails loudly.
