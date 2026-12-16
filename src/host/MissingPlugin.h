#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace pdc
{

/** Stands in for a saved plugin that could not be loaded (not installed, failed to open).

    Passes audio through with no latency, and keeps the saved description and state so saving
    the set again does not lose them. Reopening the set on a machine that has the plugin
    restores it.
*/
class MissingPlugin final : public juce::AudioProcessor
{
public:
    MissingPlugin (const juce::PluginDescription& savedDescription,
                   juce::MemoryBlock savedState,
                   const juce::String& loadError)
        : AudioProcessor (BusesProperties()
                              .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                              .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                              .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), true)),
          description (savedDescription),
          state (std::move (savedState)),
          error (loadError)
    {}

    const juce::PluginDescription& getSavedDescription() const noexcept  { return description; }
    const juce::String& getLoadError() const noexcept                    { return error; }

    const juce::String getName() const override             { return "Missing: " + description.name; }
    void prepareToPlay (double, int) override               {}
    void releaseResources() override                        {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {} // pass-through

    bool isBusesLayoutSupported (const BusesLayout&) const override { return true; }

    double getTailLengthSeconds() const override            { return 0.0; }
    bool acceptsMidi() const override                       { return true; }
    bool producesMidi() const override                      { return false; }
    juce::AudioProcessorEditor* createEditor() override     { return nullptr; }
    bool hasEditor() const override                         { return false; }
    int getNumPrograms() override                           { return 1; }
    int getCurrentProgram() override                        { return 0; }
    void setCurrentProgram (int) override                   {}
    const juce::String getProgramName (int) override        { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& dest) override  { dest = state; }
    void setStateInformation (const void* data, int size) override { state.replaceAll (data, (size_t) size); }

private:
    juce::PluginDescription description;
    juce::MemoryBlock state;
    juce::String error;
};

} // namespace pdc
