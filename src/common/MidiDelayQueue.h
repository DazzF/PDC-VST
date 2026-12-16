#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>

namespace pdc
{

/** Delays MIDI events by a fixed number of samples, carrying them across block boundaries.

    The delay can be longer than a block. Changing the delay affects only events that arrive
    afterwards; events already queued keep their scheduled time.
*/
class MidiDelayQueue
{
public:
    /** Reserves space so process() does not allocate for normal traffic. Call before playback. */
    void prepare (int bytesToReserve = 8192)
    {
        pending.ensureSize ((size_t) bytesToReserve);
        scratch.ensureSize ((size_t) bytesToReserve);
        reset();
    }

    void reset() noexcept                         { pending.clear(); }

    void setDelaySamples (int newDelay) noexcept  { delay.store (juce::jmax (0, newDelay)); }
    int getDelaySamples() const noexcept          { return delay.load(); }

    /** Replaces the events in midi with those due in this block of numSamples. */
    void process (juce::MidiBuffer& midi, int numSamples)
    {
        const auto d = delay.load();

        if (d == 0 && pending.isEmpty())
            return;

        for (const auto event : midi)
            pending.addEvent (event.data, event.numBytes, event.samplePosition + d);

        midi.clear();
        scratch.clear();

        for (const auto event : pending)
        {
            if (event.samplePosition < numSamples)
                midi.addEvent (event.data, event.numBytes, event.samplePosition);
            else
                scratch.addEvent (event.data, event.numBytes, event.samplePosition - numSamples);
        }

        pending.swapWith (scratch);
    }

private:
    juce::MidiBuffer pending, scratch;
    std::atomic<int> delay { 0 };
};

} // namespace pdc
