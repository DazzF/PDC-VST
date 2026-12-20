#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "host/SettingsPage.h"

#include <memory>
#include <vector>

namespace pdc
{

class HostProcessor;

/** Scaffold editor: load plugins from the scanned catalog, list the chain with each slot's latency
    and timing offset, bypass, remove or drag slots to reorder, and open hosted plugin windows.
    The gear opens the settings page (plug-in scanning). The rack layout and host profiles come later.
*/
class HostEditor final : public juce::AudioProcessorEditor,
                         public juce::DragAndDropContainer,
                         private juce::Timer
{
public:
    explicit HostEditor (HostProcessor&);
    ~HostEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void showPluginPicker();
    void showSettings (bool shouldShow);
    void refreshSlots();
    void postRefresh(); // refresh after the current callback returns, so rows are never deleted mid-click
    void openHostedEditor (int slotIndex);
    void layoutRows();

    static constexpr int rowHeight = 32;

    class SlotRow;
    class HostedWindow;

    HostProcessor& hostProcessor;
    juce::TextButton loadButton { "Load plugin..." };
    juce::DrawableButton settingsButton { "Settings", juce::DrawableButton::ImageFitted };
    SettingsPage settingsPage;
    juce::Component::SafePointer<juce::CallOutBox> pickerBox;
    juce::Label totalLabel;
    juce::Label missingLabel;
    juce::Component rowsContent;  // declared first so the viewport goes before it
    juce::Viewport rowsView;      // scrolls the rows when they do not fit
    std::vector<std::unique_ptr<SlotRow>> rows;
    std::vector<std::unique_ptr<HostedWindow>> windows;
    int shownChangeCount = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HostEditor)
};

} // namespace pdc
