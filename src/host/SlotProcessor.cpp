#include "host/SlotProcessor.h"

namespace pdc
{

static constexpr int numMainChannels = 2;

SlotProcessor::SlotProcessor (std::unique_ptr<juce::AudioProcessor> hostedPlugin)
    : juce::AudioProcessor (BusesProperties()
                                .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                                .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                                .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), true)),
      hosted (std::move (hostedPlugin))
{
    jassert (hosted != nullptr);
    hosted->setPlayHead (&shiftedPlayHead);
    hosted->addListener (this);
    setLatencySamples (hosted->getLatencySamples());
    resizeBypassDelay (hosted->getLatencySamples());
}

SlotProcessor::~SlotProcessor()
{
    hosted->removeListener (this);
    hosted->setPlayHead (nullptr);
}

void SlotProcessor::setInputOffsetSamples (int offsetSamples)
{
    inputOffset.store (offsetSamples);
    shiftedPlayHead.setOffsetSamples (offsetSamples);
    midiDelay.setDelaySamples (offsetSamples);
}

void SlotProcessor::setBypassed (bool shouldBypass)
{
    if (bypassed.load() == shouldBypass)
        return;

    if (shouldBypass)
    {
        // Start the bypass delay from silence rather than audio left from an earlier bypass.
        const juce::SpinLock::ScopedLockType lock (bypassDelayLock);
        bypassDelay.clear();
        bypassWritePos = 0;
    }

    bypassed.store (shouldBypass);
}

void SlotProcessor::resizeBypassDelay (int lengthInSamples)
{
    juce::AudioBuffer<float> fresh (numMainChannels, juce::jmax (0, lengthInSamples));
    fresh.clear();

    {
        const juce::SpinLock::ScopedLockType lock (bypassDelayLock);
        std::swap (bypassDelay, fresh);
        bypassWritePos = 0;
    }
    // The old buffer is freed here, outside the lock.
}

void SlotProcessor::processBypassed (juce::AudioBuffer<float>& buffer)
{
    const auto numSamples  = buffer.getNumSamples();
    const auto numChannels = juce::jmin (numMainChannels, buffer.getNumChannels());

    const juce::SpinLock::ScopedTryLockType lock (bypassDelayLock);

    if (! lock.isLocked())
    {
        for (int ch = 0; ch < numChannels; ++ch)
            buffer.clear (ch, 0, numSamples);

        return;
    }

    const auto length = bypassDelay.getNumSamples();

    if (length == 0)
        return; // no latency: plain pass-through

    for (int i = 0; i < numSamples; ++i)
    {
        for (int ch = 0; ch < numChannels; ++ch)
        {
            const auto in = buffer.getSample (ch, i);
            buffer.setSample (ch, i, bypassDelay.getSample (ch, bypassWritePos));
            bypassDelay.setSample (ch, bypassWritePos, in);
        }

        bypassWritePos = (bypassWritePos + 1) % length;
    }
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

    shiftedPlayHead.setSampleRate (sampleRate);
    midiDelay.prepare();

    setLatencySamples (hosted->getLatencySamples());
    resizeBypassDelay (hosted->getLatencySamples());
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
    shiftedPlayHead.setSource (getPlayHead());
    midiDelay.process (midi, buffer.getNumSamples());

    if constexpr (std::is_same_v<FloatType, float>)
    {
        if (bypassed.load())
        {
            processBypassed (buffer);
            midi.clear();
            return;
        }
    }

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

void SlotProcessor::audioProcessorParameterChanged (juce::AudioProcessor*, int, float)
{
    // A knob turned in the hosted plugin's editor: its saved state is now different.
    reportStateChanged();
}

void SlotProcessor::audioProcessorChanged (juce::AudioProcessor*, const juce::AudioProcessorListener::ChangeDetails& details)
{
    // Forward the hosted plugin's new latency; Chain listens to slots and rebuilds.
    if (details.latencyChanged)
    {
        resizeBypassDelay (hosted->getLatencySamples());
        setLatencySamples (hosted->getLatencySamples());
    }

    // A preset load or other change that is not a parameter (VST3 setDirty / restartComponent).
    if (details.nonParameterStateChanged || details.programChanged)
        reportStateChanged();
}

void SlotProcessor::reportStateChanged()
{
    updateHostDisplay (juce::AudioProcessorListener::ChangeDetails{}.withNonParameterStateChanged (true));
}

} // namespace pdc
