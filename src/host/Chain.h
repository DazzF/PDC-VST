#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "host/SlotProcessor.h"

#include <atomic>
#include <functional>
#include <memory>
#include <vector>

namespace pdc
{

/** A series chain of hosted plugins on an AudioProcessorGraph, with per-slot timing correction.

    Graph input channels: main (stereo) then sidechain (stereo). Output: main (stereo).
    Main audio runs through the slots in order. The sidechain inputs and the MIDI input go straight
    to every slot; the graph delays the sidechain per slot, and each slot shifts its song position
    and MIDI by its input offset. See docs/decisions/0001.

    Call all non-audio methods on the message thread.
*/
class Chain final : private juce::AudioProcessorListener,
                    private juce::AsyncUpdater
{
public:
    static constexpr int numMainChannels      = 2;
    static constexpr int numSidechainChannels = 2;
    static constexpr int numInputChannels     = numMainChannels + numSidechainChannels;

    struct SlotInfo
    {
        juce::String name;
        int latencySamples = 0;
        int inputOffsetSamples = 0; // sidechain delay, MIDI delay and song position offset
        bool bypassed = false;
    };

    Chain();
    ~Chain() override;

    void prepare (double sampleRate, int maximumBlockSize);
    void release();

    /** Audio thread. buffer must have numInputChannels channels; the main output is written to the first two. */
    void process (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, juce::AudioPlayHead* playHead);

    /** Adds a plugin at the end of the chain (or at index) and rebuilds. Returns the slot index. */
    int addSlot (std::unique_ptr<juce::AudioProcessor> plugin, int index = -1);
    void removeSlot (int index);
    void moveSlot (int fromIndex, int toIndex);

    /** Bypasses a slot. Its latency is kept (see SlotProcessor::setBypassed), so no rebuild is needed. */
    void setSlotBypassed (int index, bool shouldBypass);

    /** Removes every slot and rebuilds. */
    void clear();

    /** Called before any slot's plugin is deleted, so editor windows can close first. */
    std::function<void()> onBeforeSlotsRemoved;

    /** Increments whenever slots are added, removed or moved. */
    int getChangeCount() const noexcept              { return changeCount; }

    int getNumSlots() const noexcept                 { return (int) slots.size(); }
    SlotProcessor* getSlot (int index) const;
    std::vector<SlotInfo> getSlotInfo() const;

    /** Total latency of the chain as last built. */
    int getTotalLatencySamples() const               { return graph.getLatencySamples(); }

    /** Rewires the graph, recomputes each slot's input offset and rebuilds synchronously. */
    void rebuild();

    /** Called on the message thread after a rebuild that changed the total latency. */
    std::function<void()> onLatencyChanged;

    /** Called on the message thread when what the chain would save has changed: a slot was added,
        removed, moved or bypassed, or a hosted plugin's settings changed. Lets the host DAW mark
        its project as modified. Hosted-plugin changes arrive asynchronously. */
    std::function<void()> onStateChanged;

    /** Runs any pending asynchronous rebuild or state-change notification now. Message thread. */
    void handlePendingUpdates()                      { handleUpdateNowIfNeeded(); }

    /** Drops a pending hosted-plugin state-change notification (used after restoring a saved chain). */
    void discardPendingStateChange() noexcept        { pendingStateChange.store (false); }

private:
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override;
    void handleAsyncUpdate() override;
    void notifyStateChanged();

    juce::AudioProcessorGraph graph;
    juce::AudioProcessorGraph::Node::Ptr audioIn, audioOut, midiIn;
    std::vector<juce::AudioProcessorGraph::Node::Ptr> slots;
    int lastReportedLatency = 0;
    int changeCount = 0;
    std::atomic<bool> pendingRebuild { false }, pendingStateChange { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Chain)
};

} // namespace pdc
