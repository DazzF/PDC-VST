#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>
#include <vector>

namespace pdc
{

class HostProcessor;

/** Scaffold editor: load plugins, list the chain with each slot's latency and timing offset,
    bypass, remove or drag slots to reorder, and open hosted plugin windows.
    The rack layout and host profiles come later.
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
    void chooseAndLoadPlugin();
    void refreshSlots();
    void postRefresh(); // refresh after the current callback returns, so rows are never deleted mid-click
    void openHostedEditor (int slotIndex);

    class SlotRow;
    class HostedWindow;

    HostProcessor& processor;
    juce::TextButton loadButton { "Load plugin..." };
    juce::Label totalLabel;
    juce::Label missingLabel;
    std::vector<std::unique_ptr<SlotRow>> rows;
    std::vector<std::unique_ptr<HostedWindow>> windows;
    std::unique_ptr<juce::FileChooser> chooser;
    int shownChangeCount = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HostEditor)
};

} // namespace pdc
