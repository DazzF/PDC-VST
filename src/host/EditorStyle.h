#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace pdc::style
{

/** Colours modelled on Ableton Live's dark settings pages. */
inline const juce::Colour background   { 0xff2b2b2b };
inline const juce::Colour panel        { 0xff232323 };
inline const juce::Colour text         { 0xffd9d9d9 };
inline const juce::Colour dimText      { 0xff9a9a9a };
inline const juce::Colour rule         { 0xff4a4a4a };
inline const juce::Colour accent       { 0xffffa63d }; // Live's orange
inline const juce::Colour pill         { 0xff141414 };

/** A gear outline in a unit square, for the settings button. */
juce::Path makeGearPath();

/** Rounded "pill" buttons as on Live's settings pages. */
class PillLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    PillLookAndFeel();

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool isMouseOverButton, bool isButtonDown) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
};

} // namespace pdc::style
