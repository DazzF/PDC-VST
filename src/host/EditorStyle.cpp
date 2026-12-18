#include "host/EditorStyle.h"

namespace pdc::style
{

juce::Path makeGearPath()
{
    constexpr int teeth = 8;
    constexpr float outer = 0.5f, inner = 0.37f, hole = 0.16f;
    const juce::Point<float> c { 0.5f, 0.5f };

    juce::Path p;

    for (int i = 0; i < teeth * 4; ++i)
    {
        // Each tooth: rise, top, fall, valley.
        const auto angle = juce::MathConstants<float>::twoPi * ((float) i - 0.5f) / (float) (teeth * 4);
        const auto r = (i % 4 == 1 || i % 4 == 2) ? outer : inner;
        const auto pt = c.getPointOnCircumference (r, angle);

        if (i == 0) p.startNewSubPath (pt);
        else        p.lineTo (pt);
    }

    p.closeSubPath();
    p.addEllipse (c.x - hole, c.y - hole, hole * 2.0f, hole * 2.0f);
    p.setUsingNonZeroWinding (false);
    return p;
}

PillLookAndFeel::PillLookAndFeel()
{
    setColour (juce::TextButton::buttonColourId, pill);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::black);
    setColour (juce::TextButton::buttonOnColourId, accent);
}

void PillLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& base,
                                            bool isMouseOverButton, bool isButtonDown)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    auto fill = b.getToggleState() ? findColour (juce::TextButton::buttonOnColourId) : base;

    if (! b.isEnabled())        fill = fill.withAlpha (0.5f);
    else if (isButtonDown)      fill = fill.brighter (0.25f);
    else if (isMouseOverButton) fill = fill.brighter (0.12f);

    g.setColour (fill);
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (rule);
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
}

juce::Font PillLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return juce::FontOptions (juce::jmin (15.0f, (float) buttonHeight * 0.6f));
}

} // namespace pdc::style
