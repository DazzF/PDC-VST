#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>
#include <cmath>

namespace pdc
{

/** A playhead that reports another playhead's position moved back by a fixed number of samples.

    A plugin placed after latent plugins processes audio that is offsetSamples old, so it should
    see the song position of that audio rather than the transport's current position.

    Positions are allowed to go negative at the start of playback; how hosted plugins handle
    that is open question 3 in the problem statement.
*/
class ShiftedPlayHead final : public juce::AudioPlayHead
{
public:
    /** Returns pos moved back by offsetSamples. Pure function, used by getPosition() and the tests. */
    static PositionInfo shift (PositionInfo pos, int64_t offsetSamples, double sampleRate)
    {
        if (offsetSamples == 0 || sampleRate <= 0.0)
            return pos;

        const auto offsetSeconds = (double) offsetSamples / sampleRate;

        if (const auto t = pos.getTimeInSamples())
            pos.setTimeInSamples (*t - offsetSamples);

        if (const auto s = pos.getTimeInSeconds())
            pos.setTimeInSeconds (*s - offsetSeconds);

        const auto bpm = pos.getBpm();
        const auto ppq = pos.getPpqPosition();

        // Without a tempo the beat position cannot be converted, so it is left as reported.
        if (! bpm.hasValue() || ! ppq.hasValue() || *bpm <= 0.0)
            return pos;

        auto newPpq = *ppq - offsetSeconds * *bpm / 60.0;

        // While looping, audio from just after the loop start was played just before the loop end.
        if (pos.getIsLooping())
        {
            if (const auto loop = pos.getLoopPoints())
            {
                const auto loopLength = loop->ppqEnd - loop->ppqStart;

                if (loopLength > 0.0 && *ppq >= loop->ppqStart && newPpq < loop->ppqStart)
                    newPpq += loopLength * std::ceil ((loop->ppqStart - newPpq) / loopLength);
            }
        }

        pos.setPpqPosition (newPpq);

        // Re-derive the bar start on the same bar grid as the reported one.
        if (const auto barStart = pos.getPpqPositionOfLastBarStart())
        {
            const auto sig = pos.getTimeSignature().orFallback (TimeSignature{});
            const auto barLength = 4.0 * sig.numerator / juce::jmax (1, sig.denominator);

            if (barLength > 0.0)
            {
                const auto barsMoved = std::floor ((newPpq - *barStart) / barLength);
                pos.setPpqPositionOfLastBarStart (*barStart + barsMoved * barLength);

                if (const auto bars = pos.getBarCount())
                    pos.setBarCount (*bars + (int64_t) barsMoved);
            }
        }

        return pos;
    }

    /** The playhead to read from. Called on the audio thread each block. */
    void setSource (juce::AudioPlayHead* newSource) noexcept   { source = newSource; }

    void setOffsetSamples (int64_t newOffset) noexcept         { offset.store (newOffset); }
    int64_t getOffsetSamples() const noexcept                  { return offset.load(); }

    void setSampleRate (double newRate) noexcept               { sampleRate.store (newRate); }

    juce::Optional<PositionInfo> getPosition() const override
    {
        if (source == nullptr)
            return {};

        const auto pos = source->getPosition();

        if (! pos.hasValue())
            return pos;

        return shift (*pos, offset.load(), sampleRate.load());
    }

    bool canControlTransport() override              { return source != nullptr && source->canControlTransport(); }
    void transportPlay (bool shouldStart) override   { if (source != nullptr) source->transportPlay (shouldStart); }
    void transportRecord (bool shouldStart) override { if (source != nullptr) source->transportRecord (shouldStart); }
    void transportRewind() override                  { if (source != nullptr) source->transportRewind(); }

private:
    juce::AudioPlayHead* source = nullptr;
    std::atomic<int64_t> offset { 0 };
    std::atomic<double> sampleRate { 44100.0 };
};

} // namespace pdc
