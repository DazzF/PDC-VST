#include <juce_audio_processors/juce_audio_processors.h>

#include "common/ShiftedPlayHead.h"

namespace pdc
{

class ShiftedPlayHeadTests final : public juce::UnitTest
{
public:
    ShiftedPlayHeadTests() : juce::UnitTest ("ShiftedPlayHead", "PDC") {}

    using PositionInfo = juce::AudioPlayHead::PositionInfo;

    static constexpr double sampleRate = 48000.0;
    static constexpr double bpm = 120.0; // 0.5 s per beat, 24000 samples per beat

    static PositionInfo makePosition (int64_t samples)
    {
        PositionInfo pos;
        pos.setBpm (bpm);
        pos.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
        pos.setTimeInSamples (samples);
        pos.setTimeInSeconds ((double) samples / sampleRate);

        const auto ppq = (double) samples / sampleRate * bpm / 60.0;
        pos.setPpqPosition (ppq);
        pos.setPpqPositionOfLastBarStart (std::floor (ppq / 4.0) * 4.0);
        pos.setBarCount ((int64_t) std::floor (ppq / 4.0));
        pos.setIsPlaying (true);
        return pos;
    }

    void runTest() override
    {
        beginTest ("zero offset leaves the position unchanged");
        {
            const auto in = makePosition (96000);
            const auto out = ShiftedPlayHead::shift (in, 0, sampleRate);
            expectEquals (*out.getTimeInSamples(), *in.getTimeInSamples());
            expectEquals (*out.getPpqPosition(), *in.getPpqPosition());
        }

        beginTest ("samples, seconds and beats move back together");
        {
            const auto out = ShiftedPlayHead::shift (makePosition (96000), 2400, sampleRate); // 50 ms
            expectEquals (*out.getTimeInSamples(), (int64_t) 93600);
            expectWithinAbsoluteError (*out.getTimeInSeconds(), 1.95, 1e-9);
            expectWithinAbsoluteError (*out.getPpqPosition(), 3.9, 1e-9); // 4 beats - 0.1 beat
        }

        beginTest ("bar start and bar count follow when the shift crosses a bar line");
        {
            // 96000 samples = beat 4.0 = start of bar 1. Shifted 50 ms back: beat 3.9, bar 0.
            const auto out = ShiftedPlayHead::shift (makePosition (96000), 2400, sampleRate);
            expectWithinAbsoluteError (*out.getPpqPositionOfLastBarStart(), 0.0, 1e-9);
            expectEquals (*out.getBarCount(), (int64_t) 0);
        }

        beginTest ("bar start stays when the shift does not cross a bar line");
        {
            const auto out = ShiftedPlayHead::shift (makePosition (120000), 2400, sampleRate); // beat 5.0 -> 4.9
            expectWithinAbsoluteError (*out.getPpqPositionOfLastBarStart(), 4.0, 1e-9);
            expectEquals (*out.getBarCount(), (int64_t) 1);
        }

        beginTest ("position may go negative at the start of playback");
        {
            const auto out = ShiftedPlayHead::shift (makePosition (0), 2400, sampleRate);
            expectEquals (*out.getTimeInSamples(), (int64_t) -2400);
            expectWithinAbsoluteError (*out.getPpqPosition(), -0.1, 1e-9);
            expectWithinAbsoluteError (*out.getPpqPositionOfLastBarStart(), -4.0, 1e-9);
        }

        beginTest ("while looping, a shift before the loop start wraps to the loop end");
        {
            auto in = makePosition (192000); // beat 8.0
            in.setIsLooping (true);
            in.setLoopPoints (juce::AudioPlayHead::LoopPoints { 8.0, 16.0 });
            const auto out = ShiftedPlayHead::shift (in, 2400, sampleRate);
            expectWithinAbsoluteError (*out.getPpqPosition(), 15.9, 1e-9);
            expectWithinAbsoluteError (*out.getPpqPositionOfLastBarStart(), 12.0, 1e-9);
        }

        beginTest ("without a tempo the beat position is left alone");
        {
            PositionInfo in;
            in.setTimeInSamples (96000);
            in.setPpqPosition (4.0);
            const auto out = ShiftedPlayHead::shift (in, 2400, sampleRate);
            expectEquals (*out.getTimeInSamples(), (int64_t) 93600);
            expectEquals (*out.getPpqPosition(), 4.0);
        }

        beginTest ("getPosition reads the source and applies the offset");
        {
            struct FixedPlayHead final : juce::AudioPlayHead
            {
                juce::Optional<PositionInfo> getPosition() const override { return makePosition (96000); }
            } source;

            ShiftedPlayHead shifted;
            shifted.setSampleRate (sampleRate);
            shifted.setOffsetSamples (2400);

            expect (! shifted.getPosition().hasValue(), "no source should give no position");

            shifted.setSource (&source);
            expectEquals (*shifted.getPosition()->getTimeInSamples(), (int64_t) 93600);
        }
    }
};

static ShiftedPlayHeadTests shiftedPlayHeadTests;

} // namespace pdc
