#include <juce_audio_processors/juce_audio_processors.h>

#include "host/Chain.h"

#include <deque>
#include <vector>

namespace pdc
{

namespace
{

/** Test plugin: delays main audio by its latency and records when sidechain impulses, MIDI notes
    and playhead positions reach it. Times are absolute samples counted from prepareToPlay. */
class StubPlugin final : public juce::AudioProcessor
{
public:
    explicit StubPlugin (int latency)
        : AudioProcessor (BusesProperties()
                              .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                              .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                              .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), true))
    {
        setLatency (latency);
    }

    void setLatency (int latency)
    {
        delayLine.assign ((size_t) latency, 0.0f);
        setLatencySamples (latency);
    }

    std::vector<int64_t> mainImpulses, sidechainImpulses, midiNotes, blockPositions;

    void prepareToPlay (double, int) override
    {
        clock = 0;
        mainImpulses.clear(); sidechainImpulses.clear(); midiNotes.clear(); blockPositions.clear();
        std::fill (delayLine.begin(), delayLine.end(), 0.0f);
    }

    void releaseResources() override {}

    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        const auto sc = l.inputBuses.size() > 1 ? l.inputBuses[1] : juce::AudioChannelSet::disabled();
        return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
            && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
            && (sc.isDisabled() || sc == juce::AudioChannelSet::stereo());
    }

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override
    {
        const auto n = buffer.getNumSamples();

        if (auto* ph = getPlayHead())
            if (const auto pos = ph->getPosition())
                blockPositions.push_back (pos->getTimeInSamples().orFallback (0));

        for (const auto event : midi)
            if (event.getMessage().isNoteOn())
                midiNotes.push_back (clock + event.samplePosition);

        for (int i = 0; i < n; ++i)
        {
            if (buffer.getSample (0, i) > 0.5f)
                mainImpulses.push_back (clock + i);

            if (buffer.getNumChannels() > 2 && buffer.getSample (2, i) > 0.5f)
                sidechainImpulses.push_back (clock + i);
        }

        // Delay main audio (both channels the same) by the reported latency.
        if (! delayLine.empty())
        {
            for (int i = 0; i < n; ++i)
            {
                const auto in = buffer.getSample (0, i);
                const auto out = delayLine[writePos];
                delayLine[writePos] = in;
                writePos = (writePos + 1) % delayLine.size();
                buffer.setSample (0, i, out);
                buffer.setSample (1, i, out);
            }
        }

        clock += n;
    }

    const juce::String getName() const override              { return "Stub"; }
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
    void getStateInformation (juce::MemoryBlock&) override   {}
    void setStateInformation (const void*, int) override     {}

private:
    std::vector<float> delayLine;
    size_t writePos = 0;
    int64_t clock = 0;
};

/** Reports the transport position as the absolute sample at the start of each block. */
struct ClockPlayHead final : juce::AudioPlayHead
{
    int64_t now = 0;

    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo pos;
        pos.setTimeInSamples (now);
        pos.setIsPlaying (true);
        return pos;
    }
};

} // namespace

class ChainTimingTests final : public juce::UnitTest
{
public:
    ChainTimingTests() : juce::UnitTest ("Chain timing", "PDC") {}

    static constexpr double sampleRate = 48000.0;

    struct Run
    {
        std::vector<int64_t> outputImpulses;
    };

    /** Feeds a main impulse, a sidechain impulse and a MIDI note, all at absolute sample `at`. */
    static Run play (Chain& chain, int blockSize, int64_t at, int64_t totalSamples)
    {
        ClockPlayHead playHead;
        Run result;

        for (int64_t start = 0; start < totalSamples; start += blockSize)
        {
            juce::AudioBuffer<float> buffer (Chain::numInputChannels, blockSize);
            buffer.clear();
            juce::MidiBuffer midi;

            if (at >= start && at < start + blockSize)
            {
                const auto i = (int) (at - start);
                buffer.setSample (0, i, 1.0f);
                buffer.setSample (1, i, 1.0f);
                buffer.setSample (2, i, 1.0f);
                buffer.setSample (3, i, 1.0f);
                midi.addEvent (juce::MidiMessage::noteOn (1, 36, (juce::uint8) 100), i);
            }

            playHead.now = start;
            chain.process (buffer, midi, &playHead);

            for (int i = 0; i < blockSize; ++i)
                if (buffer.getSample (0, i) > 0.5f)
                    result.outputImpulses.push_back (start + i);
        }

        return result;
    }

    static StubPlugin& stubAt (Chain& chain, int index)
    {
        return static_cast<StubPlugin&> (chain.getSlot (index)->getHosted());
    }

    void runTest() override
    {
        beginTest ("sidechain, MIDI and song position reach a plugin after a latent one in step with its audio");
        {
            Chain chain;
            chain.addSlot (std::make_unique<StubPlugin> (100)); // e.g. Pro-MB with lookahead
            chain.addSlot (std::make_unique<StubPlugin> (0));   // e.g. ShaperBox 3
            chain.prepare (sampleRate, 64);                      // blocks smaller than the latency

            expectEquals (chain.getTotalLatencySamples(), 100);
            expectEquals (chain.getSlot (0)->getInputOffsetSamples(), 0);
            expectEquals (chain.getSlot (1)->getInputOffsetSamples(), 100);

            const auto run = play (chain, 64, 1000, 2048);
            auto& first  = stubAt (chain, 0);
            auto& second = stubAt (chain, 1);

            expect (first.mainImpulses      == std::vector<int64_t> { 1000 });
            expect (first.sidechainImpulses == std::vector<int64_t> { 1000 });
            expect (first.midiNotes         == std::vector<int64_t> { 1000 });

            expect (second.mainImpulses      == std::vector<int64_t> { 1100 }, "audio arrives after the latent plugin");
            expect (second.sidechainImpulses == std::vector<int64_t> { 1100 }, "sidechain delayed by the graph");
            expect (second.midiNotes         == std::vector<int64_t> { 1100 }, "MIDI delayed by the slot");

            expect (run.outputImpulses == std::vector<int64_t> { 1100 });

            // The second plugin's song position is the first's minus the latency ahead of it.
            expect (first.blockPositions.size() == second.blockPositions.size());

            for (size_t i = 0; i < first.blockPositions.size(); ++i)
                expectEquals (second.blockPositions[i], first.blockPositions[i] - 100);
        }

        beginTest ("offsets accumulate along a longer chain");
        {
            Chain chain;
            chain.addSlot (std::make_unique<StubPlugin> (100));
            chain.addSlot (std::make_unique<StubPlugin> (50));
            chain.addSlot (std::make_unique<StubPlugin> (0));
            chain.prepare (sampleRate, 128);

            expectEquals (chain.getTotalLatencySamples(), 150);
            expectEquals (chain.getSlot (2)->getInputOffsetSamples(), 150);

            play (chain, 128, 500, 2048);
            expect (stubAt (chain, 1).sidechainImpulses == std::vector<int64_t> { 600 });
            expect (stubAt (chain, 2).sidechainImpulses == std::vector<int64_t> { 650 });
            expect (stubAt (chain, 2).midiNotes         == std::vector<int64_t> { 650 });
        }

        beginTest ("a hosted latency change is forwarded and a rebuild updates offsets and total");
        {
            Chain chain;
            int callbacks = 0;
            chain.onLatencyChanged = [&] { ++callbacks; };

            chain.addSlot (std::make_unique<StubPlugin> (100));
            chain.addSlot (std::make_unique<StubPlugin> (0));
            chain.prepare (sampleRate, 64);
            const auto callbacksBefore = callbacks;

            stubAt (chain, 0).setLatency (300); // e.g. lookahead raised
            expectEquals (chain.getSlot (0)->getLatencySamples(), 300, "slot forwards the hosted latency");

            chain.rebuild(); // normally triggered asynchronously by the latency change

            expectEquals (chain.getTotalLatencySamples(), 300);
            expectEquals (chain.getSlot (1)->getInputOffsetSamples(), 300);
            expectEquals (callbacks, callbacksBefore + 1);

            chain.prepare (sampleRate, 64); // restart the stubs' clocks
            play (chain, 64, 1000, 2048);
            expect (stubAt (chain, 1).sidechainImpulses == std::vector<int64_t> { 1300 });
        }

        beginTest ("a bypassed latent plugin is skipped but its latency is kept, so timing does not change");
        {
            Chain chain;
            chain.addSlot (std::make_unique<StubPlugin> (100));
            chain.addSlot (std::make_unique<StubPlugin> (0));
            chain.prepare (sampleRate, 64);

            chain.setSlotBypassed (0, true);
            expect (chain.getSlotInfo()[0].bypassed);
            expectEquals (chain.getTotalLatencySamples(), 100);
            expectEquals (chain.getSlot (1)->getInputOffsetSamples(), 100);

            const auto run = play (chain, 64, 1000, 2048);

            expect (stubAt (chain, 0).mainImpulses.empty(), "bypassed plugin is not processed");
            expect (stubAt (chain, 0).midiNotes.empty());
            expect (stubAt (chain, 1).mainImpulses      == std::vector<int64_t> { 1100 }, "audio still delayed by the bypassed latency");
            expect (stubAt (chain, 1).sidechainImpulses == std::vector<int64_t> { 1100 });
            expect (run.outputImpulses == std::vector<int64_t> { 1100 });
        }

        beginTest ("bypass with a delay longer than one block, then un-bypass");
        {
            Chain chain;
            chain.addSlot (std::make_unique<StubPlugin> (300));
            chain.prepare (sampleRate, 64);
            chain.setSlotBypassed (0, true);
            expect (play (chain, 64, 1000, 2048).outputImpulses == std::vector<int64_t> { 1300 });

            chain.setSlotBypassed (0, false);
            chain.prepare (sampleRate, 64); // restart the stub's clock
            const auto run = play (chain, 64, 1000, 2048);
            expect (stubAt (chain, 0).mainImpulses == std::vector<int64_t> { 1000 }, "processing resumes");
            expect (run.outputImpulses == std::vector<int64_t> { 1300 });
        }

        beginTest ("a bypassed plugin with no latency passes audio straight through");
        {
            Chain chain;
            chain.addSlot (std::make_unique<StubPlugin> (0));
            chain.prepare (sampleRate, 64);
            chain.setSlotBypassed (0, true);
            expect (play (chain, 64, 1000, 2048).outputImpulses == std::vector<int64_t> { 1000 });
        }

        beginTest ("removing a latent plugin removes its offset from the plugins after it");
        {
            Chain chain;
            chain.addSlot (std::make_unique<StubPlugin> (100));
            chain.addSlot (std::make_unique<StubPlugin> (0));
            chain.prepare (sampleRate, 64);

            int removedCallbacks = 0;
            chain.onBeforeSlotsRemoved = [&] { ++removedCallbacks; };
            chain.removeSlot (0);

            expectEquals (removedCallbacks, 1, "editor windows are told before the plugin is deleted");
            expectEquals (chain.getNumSlots(), 1);
            expectEquals (chain.getTotalLatencySamples(), 0);
            expectEquals (chain.getSlot (0)->getInputOffsetSamples(), 0);

            chain.prepare (sampleRate, 64);
            expect (play (chain, 64, 1000, 2048).outputImpulses == std::vector<int64_t> { 1000 });
        }

        beginTest ("reordering moves the offsets with the plugins");
        {
            Chain chain;
            chain.addSlot (std::make_unique<StubPlugin> (0));
            chain.addSlot (std::make_unique<StubPlugin> (100));
            chain.prepare (sampleRate, 64);
            expectEquals (chain.getSlot (1)->getInputOffsetSamples(), 0);

            chain.moveSlot (1, 0);
            expectEquals (chain.getSlot (0)->getInputOffsetSamples(), 0);
            expectEquals (chain.getSlot (1)->getInputOffsetSamples(), 100);

            // The moved plugins carry their timing: sidechain now reaches the second slot 100 late.
            chain.prepare (sampleRate, 64);
            play (chain, 64, 1000, 2048);
            expect (stubAt (chain, 1).sidechainImpulses == std::vector<int64_t> { 1100 });
        }

        beginTest ("chain edits and hosted plugin changes are reported as state changes");
        {
            Chain chain;
            int changes = 0;
            chain.onStateChanged = [&] { ++changes; };

            chain.addSlot (std::make_unique<StubPlugin> (100));
            chain.addSlot (std::make_unique<StubPlugin> (0));
            expectEquals (changes, 2, "adding slots");

            chain.setSlotBypassed (0, true);
            expectEquals (changes, 3, "bypass");
            chain.setSlotBypassed (0, true);
            expectEquals (changes, 3, "bypassing an already bypassed slot is not a change");
            chain.setSlotBypassed (0, false);
            expectEquals (changes, 4, "un-bypass");

            chain.moveSlot (0, 1);
            expectEquals (changes, 5, "reorder");

            // A preset load or other non-parameter change in a hosted plugin arrives asynchronously.
            stubAt (chain, 0).updateHostDisplay (juce::AudioProcessorListener::ChangeDetails{}.withNonParameterStateChanged (true));
            chain.handlePendingUpdates();
            expectEquals (changes, 6, "hosted non-parameter change");

            // A parameter changed in a hosted plugin's editor.
            auto* param = new juce::AudioParameterFloat (juce::ParameterID { "p", 1 }, "P", 0.0f, 1.0f, 0.0f);
            stubAt (chain, 1).addParameter (param);
            param->setValueNotifyingHost (0.5f);
            chain.handlePendingUpdates();
            expectEquals (changes, 7, "hosted parameter change");

            // Several changes before the message thread runs are reported once.
            param->setValueNotifyingHost (0.6f);
            param->setValueNotifyingHost (0.7f);
            chain.handlePendingUpdates();
            expectEquals (changes, 8, "coalesced");

            // A latency change alone is not a settings change.
            stubAt (chain, 0).setLatency (300);
            chain.handlePendingUpdates();
            expectEquals (changes, 8, "latency only");
            expectEquals (chain.getSlot (1)->getInputOffsetSamples(), 300, "but the chain still rebuilds");

            chain.discardPendingStateChange();
            param->setValueNotifyingHost (0.8f);
            chain.discardPendingStateChange();
            chain.handlePendingUpdates();
            expectEquals (changes, 8, "a discarded pending change is not reported");

            chain.removeSlot (0);
            expectEquals (changes, 9, "remove");
            chain.clear();
            expectEquals (changes, 10, "clear");
        }

        beginTest ("moving the first slot to the end");
        {
            Chain chain;
            chain.addSlot (std::make_unique<StubPlugin> (100));
            chain.addSlot (std::make_unique<StubPlugin> (50));
            chain.addSlot (std::make_unique<StubPlugin> (0));
            chain.prepare (sampleRate, 64);

            chain.moveSlot (0, 2);
            expectEquals (chain.getSlot (0)->getLatencySamples(), 50);
            expectEquals (chain.getSlot (1)->getLatencySamples(), 0);
            expectEquals (chain.getSlot (2)->getLatencySamples(), 100);
            expectEquals (chain.getSlot (1)->getInputOffsetSamples(), 50);
            expectEquals (chain.getSlot (2)->getInputOffsetSamples(), 50);
            expectEquals (chain.getTotalLatencySamples(), 150);
        }
    }
};

static ChainTimingTests chainTimingTests;

} // namespace pdc
