#include <juce_audio_processors/juce_audio_processors.h>

#include "host/ChainState.h"
#include "host/MissingPlugin.h"

#include <set>

namespace pdc
{

namespace
{

/** Minimal plugin instance with a name, a latency and one saved setting. */
class FakeInstance final : public juce::AudioPluginInstance
{
public:
    FakeInstance (juce::String pluginName, int latency, int initialSetting = 0)
        : AudioPluginInstance (BusesProperties()
                                   .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                                   .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                                   .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), true)),
          setting (initialSetting),
          name (std::move (pluginName))
    {
        setLatencySamples (latency);
    }

    int setting;

    void fillInPluginDescription (juce::PluginDescription& d) const override
    {
        d.name = name;
        d.descriptiveName = name;
        d.pluginFormatName = "Fake";
        d.manufacturerName = "Test";
        d.fileOrIdentifier = "fake:" + name;
        d.uniqueId = d.deprecatedUid = name.hashCode();
        d.isInstrument = false;
    }

    void getStateInformation (juce::MemoryBlock& dest) override
    {
        dest.reset();
        juce::MemoryOutputStream (dest, false).writeInt (setting);
    }

    void setStateInformation (const void* data, int size) override
    {
        juce::MemoryInputStream in (data, (size_t) size, false);
        setting = in.readInt();
    }

    const juce::String getName() const override              { return name; }
    void prepareToPlay (double, int) override                {}
    void releaseResources() override                         {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override { return true; }
    double getTailLengthSeconds() const override             { return 0.0; }
    bool acceptsMidi() const override                        { return true; }
    bool producesMidi() const override                       { return false; }
    juce::AudioProcessorEditor* createEditor() override      { return nullptr; }
    bool hasEditor() const override                          { return false; }
    int getNumPrograms() override                            { return 1; }
    int getCurrentProgram() override                         { return 0; }
    void setCurrentProgram (int) override                    {}
    const juce::String getProgramName (int) override         { return {}; }
    void changeProgramName (int, const juce::String&) override {}

private:
    juce::String name;
};

/** A factory that knows the latency of each "installed" plugin by name. */
ChainState::PluginFactory makeFactory (std::map<juce::String, int> installed)
{
    return [installed] (const juce::PluginDescription& d, juce::String& error) -> std::unique_ptr<juce::AudioProcessor>
    {
        const auto it = installed.find (d.name);

        if (it == installed.end())
        {
            error = d.name + " is not installed";
            return nullptr;
        }

        return std::make_unique<FakeInstance> (d.name, it->second);
    };
}

FakeInstance* fakeAt (Chain& chain, int index)
{
    return dynamic_cast<FakeInstance*> (&chain.getSlot (index)->getHosted());
}

} // namespace

class ChainStateTests final : public juce::UnitTest
{
public:
    ChainStateTests() : juce::UnitTest ("Chain state", "PDC") {}

    void runTest() override
    {
        const auto allInstalled = makeFactory ({ { "Lookahead MB", 100 }, { "Shaper", 0 } });

        beginTest ("save and restore keeps plugins, order, settings and offsets");
        {
            Chain original;
            original.addSlot (std::make_unique<FakeInstance> ("Lookahead MB", 100, 7));
            original.addSlot (std::make_unique<FakeInstance> ("Shaper", 0, 42));
            const auto xml = ChainState::save (original);

            Chain restored;
            const auto result = ChainState::restore (restored, *xml, allInstalled);

            expectEquals (result.numRestored, 2);
            expect (result.missing.isEmpty());
            expectEquals (restored.getNumSlots(), 2);
            expectEquals (restored.getSlot (0)->getName(), juce::String ("Lookahead MB"));
            expectEquals (restored.getSlot (1)->getName(), juce::String ("Shaper"));
            expectEquals (fakeAt (restored, 0)->setting, 7);
            expectEquals (fakeAt (restored, 1)->setting, 42);
            expectEquals (restored.getSlot (1)->getInputOffsetSamples(), 100, "offsets recomputed on restore");
        }

        beginTest ("bypass is saved and restored");
        {
            Chain original;
            original.addSlot (std::make_unique<FakeInstance> ("Lookahead MB", 100));
            original.addSlot (std::make_unique<FakeInstance> ("Shaper", 0));
            original.setSlotBypassed (1, true);

            Chain restored;
            ChainState::restore (restored, *ChainState::save (original), allInstalled);
            expect (! restored.getSlot (0)->isBypassed());
            expect (restored.getSlot (1)->isBypassed());
        }

        beginTest ("state survives a binary round trip as the host stores it");
        {
            Chain original;
            original.addSlot (std::make_unique<FakeInstance> ("Shaper", 0, 5));

            juce::MemoryBlock block;
            juce::AudioProcessor::copyXmlToBinary (*ChainState::save (original), block);
            const auto xml = juce::AudioProcessor::getXmlFromBinary (block.getData(), (int) block.getSize());
            expect (xml != nullptr);

            Chain restored;
            ChainState::restore (restored, *xml, allInstalled);
            expectEquals (restored.getNumSlots(), 1);
            expectEquals (fakeAt (restored, 0)->setting, 5);
        }

        beginTest ("restore replaces the existing chain");
        {
            Chain source;
            source.addSlot (std::make_unique<FakeInstance> ("Shaper", 0, 1));
            const auto xml = ChainState::save (source);

            Chain target;
            target.addSlot (std::make_unique<FakeInstance> ("Lookahead MB", 100));
            target.addSlot (std::make_unique<FakeInstance> ("Lookahead MB", 100));
            const auto changesBefore = target.getChangeCount();
            ChainState::restore (target, *xml, allInstalled);

            expectEquals (target.getNumSlots(), 1);
            expectEquals (target.getTotalLatencySamples(), 0);
            expect (target.getChangeCount() != changesBefore);
        }

        beginTest ("a missing plugin becomes a pass-through placeholder that keeps its saved settings");
        {
            Chain original;
            original.addSlot (std::make_unique<FakeInstance> ("Lookahead MB", 100, 7));
            original.addSlot (std::make_unique<FakeInstance> ("Shaper", 0, 42));
            const auto xml = ChainState::save (original);

            // Open the set on a machine without "Lookahead MB".
            Chain partial;
            const auto result = ChainState::restore (partial, *xml, makeFactory ({ { "Shaper", 0 } }));

            expectEquals (result.numRestored, 1);
            expect (result.missing == juce::StringArray { "Lookahead MB" });
            expectEquals (partial.getNumSlots(), 2);
            expect (dynamic_cast<MissingPlugin*> (&partial.getSlot (0)->getHosted()) != nullptr);
            expectEquals (partial.getSlot (0)->getName(), juce::String ("Missing: Lookahead MB"));
            expectEquals (partial.getSlot (1)->getInputOffsetSamples(), 0, "placeholder has no latency");

            // Save there, reopen where it is installed: nothing was lost.
            const auto resaved = ChainState::save (partial);
            Chain full;
            const auto fullResult = ChainState::restore (full, *resaved, allInstalled);

            expectEquals (fullResult.numRestored, 2);
            expectEquals (fakeAt (full, 0)->setting, 7);
            expectEquals (fakeAt (full, 1)->setting, 42);
            expectEquals (full.getSlot (1)->getInputOffsetSamples(), 100);
        }

        beginTest ("unknown root tag or a newer version restores nothing");
        {
            Chain chain;
            chain.addSlot (std::make_unique<FakeInstance> ("Shaper", 0));

            juce::XmlElement wrongTag ("SomethingElse");
            ChainState::restore (chain, wrongTag, allInstalled);
            expectEquals (chain.getNumSlots(), 0);

            juce::XmlElement future (ChainState::rootTag);
            future.setAttribute ("version", ChainState::currentVersion + 1);
            future.createNewChildElement (ChainState::slotTag);
            ChainState::restore (chain, future, allInstalled);
            expectEquals (chain.getNumSlots(), 0);
        }

        beginTest ("a slot with a damaged description is skipped");
        {
            Chain original;
            original.addSlot (std::make_unique<FakeInstance> ("Shaper", 0, 3));
            auto xml = ChainState::save (original);
            xml->createNewChildElement (ChainState::slotTag); // no PLUGIN child

            Chain restored;
            const auto result = ChainState::restore (restored, *xml, allInstalled);
            expectEquals (result.numRestored, 1);
            expectEquals (restored.getNumSlots(), 1);
        }
    }
};

static ChainStateTests chainStateTests;

} // namespace pdc
