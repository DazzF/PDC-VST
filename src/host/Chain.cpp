#include "host/Chain.h"

namespace pdc
{

using Graph      = juce::AudioProcessorGraph;
using IOProc     = Graph::AudioGraphIOProcessor;
using UpdateKind = Graph::UpdateKind;

Chain::Chain()
{
    graph.setBusesLayout ({ { juce::AudioChannelSet::discreteChannels (numInputChannels) },
                            { juce::AudioChannelSet::stereo() } });

    audioIn  = graph.addNode (std::make_unique<IOProc> (IOProc::audioInputNode),  {}, UpdateKind::none);
    audioOut = graph.addNode (std::make_unique<IOProc> (IOProc::audioOutputNode), {}, UpdateKind::none);
    midiIn   = graph.addNode (std::make_unique<IOProc> (IOProc::midiInputNode),   {}, UpdateKind::none);

    rebuild();
}

Chain::~Chain()
{
    cancelPendingUpdate();

    for (auto& node : slots)
        node->getProcessor()->removeListener (this);
}

void Chain::prepare (double sampleRate, int maximumBlockSize)
{
    // Prepare for the host's largest block so the graph never splits a block; split blocks get an
    // invalid playhead after the first chunk.
    graph.setRateAndBufferSizeDetails (sampleRate, maximumBlockSize);
    graph.prepareToPlay (sampleRate, maximumBlockSize);
    rebuild();
}

void Chain::release()
{
    graph.releaseResources();
}

void Chain::process (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, juce::AudioPlayHead* playHead)
{
    jassert (buffer.getNumChannels() >= numInputChannels);
    graph.setPlayHead (playHead);
    graph.processBlock (buffer, midi);
}

int Chain::addSlot (std::unique_ptr<juce::AudioProcessor> plugin, int index)
{
    auto node = graph.addNode (std::make_unique<SlotProcessor> (std::move (plugin)), {}, UpdateKind::none);
    node->getProcessor()->addListener (this);

    if (index < 0 || index > getNumSlots())
        index = getNumSlots();

    slots.insert (slots.begin() + index, node);
    ++changeCount;
    rebuild();
    notifyStateChanged();
    return index;
}

void Chain::removeSlot (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumSlots()))
        return;

    if (onBeforeSlotsRemoved != nullptr)
        onBeforeSlotsRemoved();

    auto node = slots[(size_t) index];
    node->getProcessor()->removeListener (this);
    slots.erase (slots.begin() + index);
    graph.removeNode (node->nodeID, UpdateKind::none);
    ++changeCount;
    rebuild();
    notifyStateChanged();
}

void Chain::clear()
{
    if (slots.empty())
        return;

    if (onBeforeSlotsRemoved != nullptr)
        onBeforeSlotsRemoved();

    for (auto& node : slots)
    {
        node->getProcessor()->removeListener (this);
        graph.removeNode (node->nodeID, UpdateKind::none);
    }

    slots.clear();
    ++changeCount;
    rebuild();
    notifyStateChanged();
}

void Chain::moveSlot (int fromIndex, int toIndex)
{
    if (! juce::isPositiveAndBelow (fromIndex, getNumSlots()) || ! juce::isPositiveAndBelow (toIndex, getNumSlots()))
        return;

    auto node = slots[(size_t) fromIndex];
    slots.erase (slots.begin() + fromIndex);
    slots.insert (slots.begin() + toIndex, node);
    ++changeCount;
    rebuild();
    notifyStateChanged();
}

void Chain::setSlotBypassed (int index, bool shouldBypass)
{
    if (auto* slot = getSlot (index))
    {
        if (slot->isBypassed() == shouldBypass)
            return;

        slot->setBypassed (shouldBypass);
        notifyStateChanged();
    }
}

SlotProcessor* Chain::getSlot (int index) const
{
    if (! juce::isPositiveAndBelow (index, getNumSlots()))
        return nullptr;

    return static_cast<SlotProcessor*> (slots[(size_t) index]->getProcessor());
}

std::vector<Chain::SlotInfo> Chain::getSlotInfo() const
{
    std::vector<SlotInfo> result;

    for (int i = 0; i < getNumSlots(); ++i)
    {
        const auto* slot = getSlot (i);
        result.push_back ({ slot->getName(), slot->getLatencySamples(), slot->getInputOffsetSamples(), slot->isBypassed() });
    }

    return result;
}

void Chain::rebuild()
{
    for (const auto& c : graph.getConnections())
        graph.removeConnection (c, UpdateKind::none);

    auto previous = audioIn->nodeID;
    int offset = 0;

    for (auto& node : slots)
    {
        auto* slot = static_cast<SlotProcessor*> (node->getProcessor());

        for (int ch = 0; ch < numMainChannels; ++ch)
            graph.addConnection ({ { previous, ch }, { node->nodeID, ch } }, UpdateKind::none);

        // Sidechain straight from the graph input: the graph delays it by the latency ahead of this slot.
        for (int ch = numMainChannels; ch < numInputChannels; ++ch)
            graph.addConnection ({ { audioIn->nodeID, ch }, { node->nodeID, ch } }, UpdateKind::none);

        graph.addConnection ({ { midiIn->nodeID, Graph::midiChannelIndex },
                               { node->nodeID,   Graph::midiChannelIndex } }, UpdateKind::none);

        slot->setInputOffsetSamples (offset);
        offset += slot->getLatencySamples();
        previous = node->nodeID;
    }

    for (int ch = 0; ch < numMainChannels; ++ch)
        graph.addConnection ({ { previous, ch }, { audioOut->nodeID, ch } }, UpdateKind::none);

    graph.rebuild();

    if (std::exchange (lastReportedLatency, graph.getLatencySamples()) != lastReportedLatency
        && onLatencyChanged != nullptr)
        onLatencyChanged();
}

void Chain::audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails& details)
{
    // May arrive on any thread; act on the message thread.
    if (details.latencyChanged)
        pendingRebuild.store (true);

    if (details.nonParameterStateChanged)
        pendingStateChange.store (true);

    if (details.latencyChanged || details.nonParameterStateChanged)
        triggerAsyncUpdate();
}

void Chain::handleAsyncUpdate()
{
    if (pendingRebuild.exchange (false))
        rebuild();

    if (pendingStateChange.exchange (false))
        notifyStateChanged();
}

void Chain::notifyStateChanged()
{
    if (onStateChanged != nullptr)
        onStateChanged();
}

} // namespace pdc
