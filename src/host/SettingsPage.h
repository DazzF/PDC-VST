#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "host/EditorStyle.h"
#include "host/PluginCatalog.h"

#include <functional>

namespace pdc
{

/** PDC's settings, laid out like Ableton Live's: a section heading with a rule, then rows with a
    label on the left and a control on the right. For now one section, Plug-In Sources, with
    Rescan. See docs/decisions/0002. */
class SettingsPage final : public juce::Component,
                           private juce::Timer
{
public:
    explicit SettingsPage (PluginCatalog&);
    ~SettingsPage() override;

    std::function<void()> onDone;

    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;

private:
    void timerCallback() override;
    void updateStatus();
    bool scannerMissing = false;

    PluginCatalog& catalog;
    style::PillLookAndFeel pills;
    juce::Label title, sectionTitle, rescanLabel, status;
    juce::TextButton rescanButton { "Rescan" }, doneButton { "Done" };
    juce::Rectangle<int> sectionRule;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SettingsPage)
};

} // namespace pdc
