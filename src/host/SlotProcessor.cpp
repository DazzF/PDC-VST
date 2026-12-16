#include "host/SlotProcessor.h"

namespace pdc
{

SlotProcessor::SlotProcessor (std::unique_ptr<juce::AudioProcessor> hostedPlugin)
    : juce::AudioProcessor (BusesProperties()
                                .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                                .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                                .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), true)),
      hosted (std::move (hostedPlugin))
{
    jassert (hosted != nullptr);
    hosted->setPlayHead (&playHead);
    hosted->addListener (this);
    setLatencySamples (hosted->getLatencySamples());
}

SlotProcessor::~SlotProcessor()
{
    hosted->removeListener (this);
    hosted->setPlayHead (nullptr);
}

void SlotProcessor::setInputOffsetSamples (int offsetSamples)
{
    inputOffset.store (offsetSamples);
    playHead.setOffsetSamples (offsetSamples);
    midiDelay.setDelaySamples (offsetSamples);
}

const juce::String SlotProcessor::getName() const
{
    return hosted->getName();
}

void SlotProcessor::configureHostedLayout()
{
    // Ask for main stereo plus a stereo sidechain; fall back to main only if the plugin has no sidechain.
    auto layout = hosted->getBusesLayout();

    if (! layout.inputBuses.isEmpty())   layout.inputBuses.getReference (0)  = juce::AudioChannelSet::stereo();
    if (! layout.outputBuses.isEmpty())  layout.outputBuses.getReference (0) = juce::AudioChannelSet::stereo();

    if (layout.inputBuses.size() > 1)
    {
        layout.inputBuses.getReference (1) = juce::AudioChannelSet::stereo();

        if (! hosted->setBusesLayout (layout))
        {
            layout.inputBuses.getReference (1) = juce::AudioChannelSet::disabled();
            hosted->setBusesLayout (layout);
        }
    }
    else
    {
        hosted->setBusesLayout (layout);
    }
}

void SlotProcessor::prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock)
{
    configureHostedLayout();
    hosted->setRateAndBufferSizeDetails (sampleRate, maximumExpectedSamplesPerBlock);
    hosted->prepareToPlay (sampleRate, maximumExpectedSamplesPerBlock);

    playHead.setSampleRate (sampleRate);
    midiDelay.prepare();

    setLatencySamples (hosted->getLatencySamples());
}

void SlotProcessor::releaseResources()
{
    hosted->releaseResources();
    midiDelay.reset();
}

void SlotProcessor::reset()
{
    hosted->reset();
    midiDelay.reset();
}

bool SlotProcessor::isBusesLayoutSupported (const BusesLayout& layout) const
{
    const auto mainIn  = layout.getMainInputChannelSet();
    const auto mainOut = layout.getMainOutputChannelSet();

    if (mainIn != juce::AudioChannelSet::stereo() || mainOut != juce::AudioChannelSet::stereo())
        return false;

    const auto sidechain = layout.inputBuses.size() > 1 ? layout.inputBuses[1] : juce::AudioChannelSet::disabled();
    return sidechain.isDisabled() || sidechain == juce::AudioChannelSet::stereo();
}

template <typename FloatType>
void SlotProcessor::processHosted (juce::AudioBuffer<FloatType>& buffer, juce::MidiBuffer& midi)
{
    // The graph sets this slot's playhead every block; hand it on, shifted, to the hosted plugin.
    playHead.setSource (getPlayHead());
    midiDelay.process (midi, buffer.getNumSamples());

    // The hosted plugin may have fewer channels than the slot (no sidechain): give it a view of the
    // channels it expects.
    const auto hostedChannels = juce::jmax (hosted->getTotalNumInputChannels(),
                                            hosted->getTotalNumOutputChannels());
    const auto numChannels = juce::jmin (hostedChannels, buffer.getNumChannels());

    juce::AudioBuffer<FloatType> view (buffer.getArrayOfWritePointers(), numChannels, buffer.getNumSamples());
    hosted->processBlock (view, midi);
}

void SlotProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    processHosted (buffer, midi);
}

void SlotProcessor::processBlock (juce::AudioBuffer<double>& buffer, juce::MidiBuffer& midi)
{
    processHosted (buffer, midi);
}

void SlotProcessor::audioProcessorChanged (juce::AudioProcessor*, const juce::AudioProcessorListener::ChangeDetails& details)
{
    // Forward the hosted plugin's new latency; Chain listens to slots and rebuilds.
    if (details.latencyChanged)
        setLatencySamples (hosted->getLatencySamples());
}

} // namespace pdc
