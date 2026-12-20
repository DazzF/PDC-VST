#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "common/MidiDelayQueue.h"
#include "common/ShiftedPlayHead.h"

#include <atomic>
#include <memory>

namespace pdc
{

/** Graph node that wraps one hosted plugin and corrects its timing.

    The graph delays the slot's sidechain input to match the latency ahead of it. The slot adds
    what the graph does not do: it gives the hosted plugin a song position moved back by its input
    offset, and delays incoming MIDI by the same amount. See docs/decisions/0001.

    Buses: main stereo in/out, plus a stereo sidechain input.
*/
class SlotProcessor final : public juce::AudioProcessor,
                            private juce::AudioProcessorListener
{
public:
    explicit SlotProcessor (std::unique_ptr<juce::AudioProcessor> hostedPlugin);
    ~SlotProcessor() override;

    juce::AudioProcessor& getHosted() noexcept               { return *hosted; }
    const juce::AudioProcessor& getHosted() const noexcept   { return *hosted; }

    /** Bypass: the hosted plugin is not processed, but main audio is still delayed by its latency,
        so the chain's timing and reported latency do not change. Any thread. */
    void setBypassed (bool shouldBypass);
    bool isBypassed() const noexcept                         { return bypassed.load(); }

    /** Total latency of the slots before this one. Set by Chain on every rebuild. */
    void setInputOffsetSamples (int offsetSamples);
    int getInputOffsetSamples() const noexcept               { return inputOffset.load(); }

    //==============================================================================
    const juce::String getName() const override;
    void prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock) override;
    void releaseResources() override;
    void reset() override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock (juce::AudioBuffer<double>&, juce::MidiBuffer&) override;
    bool supportsDoublePrecisionProcessing() const override  { return false; } // v1: single precision only

    bool isBusesLayoutSupported (const BusesLayout&) const override;

    double getTailLengthSeconds() const override             { return hosted->getTailLengthSeconds(); }
    bool acceptsMidi() const override                        { return true; }
    bool producesMidi() const override                       { return false; }

    bool hasEditor() const override                          { return false; }
    juce::AudioProcessorEditor* createEditor() override      { return nullptr; }

    int getNumPrograms() override                            { return 1; }
    int getCurrentProgram() override                         { return 0; }
    void setCurrentProgram (int) override                    {}
    const juce::String getProgramName (int) override         { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override { hosted->getStateInformation (destData); }
    void setStateInformation (const void* data, int size) override  { hosted->setStateInformation (data, size); }

private:
    template <typename FloatType>
    void processHosted (juce::AudioBuffer<FloatType>&, juce::MidiBuffer&);

    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override;
    void audioProcessorChanged (juce::AudioProcessor*, const juce::AudioProcessorListener::ChangeDetails&) override;

    /** Tells this slot's listeners (Chain) that the hosted plugin's settings changed. */
    void reportStateChanged();

    void configureHostedLayout();
    void resizeBypassDelay (int lengthInSamples);
    void processBypassed (juce::AudioBuffer<float>&);

    std::unique_ptr<juce::AudioProcessor> hosted;
    ShiftedPlayHead shiftedPlayHead;
    MidiDelayQueue midiDelay;
    std::atomic<int> inputOffset { 0 };

    // Delay line used while bypassed, exactly the hosted latency long. Resized off the audio
    // thread; the audio thread only try-locks and outputs silence for a block if it loses the race.
    std::atomic<bool> bypassed { false };
    juce::SpinLock bypassDelayLock;
    juce::AudioBuffer<float> bypassDelay;
    int bypassWritePos = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SlotProcessor)
};

} // namespace pdc
