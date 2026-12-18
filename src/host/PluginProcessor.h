#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "host/Chain.h"
#include "host/PluginCatalog.h"

namespace pdc
{

/** The PDC Host plugin: hosts a series chain and keeps each hosted plugin in step with its audio.

    Buses: main stereo in/out and an optional stereo sidechain input (Live: Sidechain > Audio From).
    Accepts MIDI (Live: MIDI To this track > PDC Host).
*/
class HostProcessor final : public juce::AudioProcessor,
                            private juce::AsyncUpdater
{
public:
    HostProcessor();
    ~HostProcessor() override;

    Chain& getChain() noexcept                                { return chain; }
    juce::AudioPluginFormatManager& getFormatManager() noexcept { return formatManager; }

    /** Loads a plugin at the end of the chain. Message thread. */
    juce::Result loadPlugin (const juce::PluginDescription&);

    /** The scanned plugins, shared by every PDC instance in this process. */
    PluginCatalog& getCatalog() noexcept                      { return *catalog; }

    /** Names of plugins that could not be loaded when the state was last restored. */
    const juce::StringArray& getMissingPlugins() const noexcept { return missingPlugins; }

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

    /** Saves the chain (plugins, order, each plugin's state). See ChainState. */
    void getStateInformation (juce::MemoryBlock&) override;

    /** Restores the chain. Plugins are created on the message thread; if called on another thread
        the restore is deferred to it. */
    void setStateInformation (const void*, int) override;

private:
    void restoreState (const juce::XmlElement&);
    void handleAsyncUpdate() override;

    Chain chain;
    juce::AudioPluginFormatManager formatManager;
    juce::SharedResourcePointer<PluginCatalog> catalog;
    juce::AudioBuffer<float> graphBuffer; // main + sidechain, so the graph always sees four inputs
    juce::StringArray missingPlugins;

    juce::CriticalSection pendingLock;
    std::unique_ptr<juce::XmlElement> pendingState;

    // While restoring, and for a short time after (plugins finish loading asynchronously), chain
    // changes are not reported to the DAW, so opening a project does not mark it modified.
    bool restoring = false;
    juce::uint32 quietUntilMs = 0;
    static constexpr juce::uint32 quietAfterRestoreMs = 2000;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HostProcessor)
};

} // namespace pdc
