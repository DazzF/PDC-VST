#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "host/Chain.h"

namespace pdc
{

/** The PDC Host plugin: hosts a series chain and keeps each hosted plugin in step with its audio.

    Buses: main stereo in/out and an optional stereo sidechain input (Live: Sidechain > Audio From).
    Accepts MIDI (Live: MIDI To this track > PDC Host).
*/
class HostProcessor final : public juce::AudioProcessor
{
public:
    HostProcessor();
    ~HostProcessor() override = default;

    Chain& getChain() noexcept                                { return chain; }
    juce::AudioPluginFormatManager& getFormatManager() noexcept { return formatManager; }

    /** Loads the first plugin found in a VST3 file at the end of the chain. Message thread. */
    juce::Result loadPlugin (const juce::File& file);

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                           { return true; }

    const juce::String getName() const override               { return JucePlugin_Name; }
    bool acceptsMidi() const override                         { return true; }
    bool producesMidi() const override                        { return false; }
    bool isMidiEffect() const override                        { return false; }
    double getTailLengthSeconds() const override              { return 0.0; }

    int getNumPrograms() override                             { return 1; }
    int getCurrentProgram() override                          { return 0; }
    void setCurrentProgram (int) override                     {}
    const juce::String getProgramName (int) override          { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    // TODO: save hosted plugin descriptions and states (requirement "Saves and recalls state").
    void getStateInformation (juce::MemoryBlock&) override    {}
    void setStateInformation (const void*, int) override      {}

private:
    Chain chain;
    juce::AudioPluginFormatManager formatManager;
    juce::AudioBuffer<float> graphBuffer; // main + sidechain, so the graph always sees four inputs

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HostProcessor)
};

} // namespace pdc
