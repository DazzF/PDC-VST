#include "host/PluginProcessor.h"
#include "host/PluginEditor.h"

namespace pdc
{

HostProcessor::HostProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                          .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), true))
{
    juce::addDefaultFormatsToManager (formatManager);

    chain.onLatencyChanged = [this] { setLatencySamples (chain.getTotalLatencySamples()); };
}

juce::Result HostProcessor::loadPlugin (const juce::File& file)
{
    juce::OwnedArray<juce::PluginDescription> types;

    for (auto* format : formatManager.getFormats())
        if (format->fileMightContainThisPluginType (file.getFullPathName()))
            format->findAllTypesForFile (types, file.getFullPathName());

    if (types.isEmpty())
        return juce::Result::fail ("No plugin found in " + file.getFileName());

    juce::String error;
    auto instance = formatManager.createPluginInstance (*types.getFirst(),
                                                        getSampleRate() > 0.0 ? getSampleRate() : 44100.0,
                                                        getBlockSize() > 0 ? getBlockSize() : 512,
                                                        error);
    if (instance == nullptr)
        return juce::Result::fail (error);

    // The graph swaps in the new render sequence without blocking the audio thread.
    chain.addSlot (std::move (instance));
    setLatencySamples (chain.getTotalLatencySamples());
    return juce::Result::ok();
}

void HostProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    graphBuffer.setSize (Chain::numInputChannels, samplesPerBlock);
    chain.prepare (sampleRate, samplesPerBlock);
    setLatencySamples (chain.getTotalLatencySamples());
}

void HostProcessor::releaseResources()
{
    chain.release();
}

bool HostProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainInputChannelSet()  != juce::AudioChannelSet::stereo()
     || layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    const auto sidechain = layouts.inputBuses.size() > 1 ? layouts.inputBuses[1] : juce::AudioChannelSet::disabled();
    return sidechain.isDisabled() || sidechain == juce::AudioChannelSet::stereo();
}

void HostProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const auto numSamples = buffer.getNumSamples();
    graphBuffer.setSize (Chain::numInputChannels, numSamples, false, false, true);

    // Main input into channels 0-1, sidechain (or silence if the host has none) into 2-3.
    const auto mainIn = getBusBuffer (buffer, true, 0);

    for (int ch = 0; ch < Chain::numMainChannels; ++ch)
        graphBuffer.copyFrom (ch, 0, mainIn, juce::jmin (ch, mainIn.getNumChannels() - 1), 0, numSamples);

    const auto sidechainEnabled = getBusCount (true) > 1 && getBus (true, 1)->isEnabled();

    for (int ch = 0; ch < Chain::numSidechainChannels; ++ch)
    {
        const auto dest = Chain::numMainChannels + ch;

        if (sidechainEnabled)
        {
            const auto sidechain = getBusBuffer (buffer, true, 1);
            graphBuffer.copyFrom (dest, 0, sidechain, juce::jmin (ch, sidechain.getNumChannels() - 1), 0, numSamples);
        }
        else
        {
            graphBuffer.clear (dest, 0, numSamples);
        }
    }

    chain.process (graphBuffer, midi, getPlayHead());

    auto mainOut = getBusBuffer (buffer, false, 0);

    for (int ch = 0; ch < mainOut.getNumChannels(); ++ch)
        mainOut.copyFrom (ch, 0, graphBuffer, juce::jmin (ch, Chain::numMainChannels - 1), 0, numSamples);

    midi.clear();
}

juce::AudioProcessorEditor* HostProcessor::createEditor()
{
    return new HostEditor (*this);
}

} // namespace pdc

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new pdc::HostProcessor();
}
