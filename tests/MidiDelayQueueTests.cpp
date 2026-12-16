#include <juce_audio_processors/juce_audio_processors.h>

#include "common/MidiDelayQueue.h"

#include <vector>

namespace pdc
{

class MidiDelayQueueTests final : public juce::UnitTest
{
public:
    MidiDelayQueueTests() : juce::UnitTest ("MidiDelayQueue", "PDC") {}

    /** Feeds one note-on at absolute sample `at`, runs blocks of blockSize, returns absolute output times. */
    static std::vector<int> run (int delay, int blockSize, int at, int totalSamples)
    {
        MidiDelayQueue queue;
        queue.prepare();
        queue.setDelaySamples (delay);

        std::vector<int> outputTimes;

        for (int blockStart = 0; blockStart < totalSamples; blockStart += blockSize)
        {
            juce::MidiBuffer midi;

            if (at >= blockStart && at < blockStart + blockSize)
                midi.addEvent (juce::MidiMessage::noteOn (1, 36, (juce::uint8) 100), at - blockStart);

            queue.process (midi, blockSize);

            for (const auto event : midi)
                outputTimes.push_back (blockStart + event.samplePosition);
        }

        return outputTimes;
    }

    void runTest() override
    {
        beginTest ("zero delay passes events through");
        expect (run (0, 512, 100, 2048) == std::vector<int> { 100 });

        beginTest ("delay within one block");
        expect (run (50, 512, 100, 2048) == std::vector<int> { 150 });

        beginTest ("delay carries the event into the next block");
        expect (run (500, 512, 100, 2048) == std::vector<int> { 600 });

        beginTest ("delay longer than several blocks");
        expect (run (3000, 256, 10, 8192) == std::vector<int> { 3010 });

        beginTest ("event lands exactly on a block boundary");
        expect (run (412, 512, 100, 2048) == std::vector<int> { 512 });

        beginTest ("order of several events is kept");
        {
            MidiDelayQueue queue;
            queue.prepare();
            queue.setDelaySamples (600);

            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn  (1, 36, (juce::uint8) 100), 0);
            midi.addEvent (juce::MidiMessage::noteOff (1, 36), 10);
            queue.process (midi, 512);
            expect (midi.isEmpty());

            queue.process (midi, 512);
            std::vector<int> times;
            std::vector<bool> isOn;

            for (const auto event : midi)
            {
                times.push_back (event.samplePosition);
                isOn.push_back (event.getMessage().isNoteOn());
            }

            expect (times == std::vector<int> { 88, 98 });
            expect (isOn == std::vector<bool> { true, false });
        }
    }
};

static MidiDelayQueueTests midiDelayQueueTests;

} // namespace pdc
