#include "host/PluginEditor.h"
#include "host/MissingPlugin.h"
#include "host/PluginProcessor.h"

namespace pdc
{

namespace
{
    juce::String samplesToText (int samples, double sampleRate)
    {
        const auto ms = sampleRate > 0.0 ? 1000.0 * samples / sampleRate : 0.0;
        return juce::String (samples) + " smp (" + juce::String (ms, 2) + " ms)";
    }
}

//==============================================================================
/** One row per hosted plugin: name, latency, sidechain delay, song position offset, edit button. */
class HostEditor::SlotRow final : public juce::Component
{
public:
    explicit SlotRow (std::function<void()> onEdit)
    {
        addAndMakeVisible (text);
        addAndMakeVisible (editButton);
        editButton.onClick = std::move (onEdit);
    }

    void update (const Chain::SlotInfo& info, double sampleRate)
    {
        text.setText (info.name
                        + "   latency " + samplesToText (info.latencySamples, sampleRate)
                        + "   sidechain/MIDI delay " + samplesToText (info.inputOffsetSamples, sampleRate)
                        + "   song position -" + samplesToText (info.inputOffsetSamples, sampleRate),
                      juce::dontSendNotification);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (4);
        editButton.setBounds (r.removeFromRight (60));
        text.setBounds (r);
    }

private:
    juce::Label text;
    juce::TextButton editButton { "Edit" };
};

//==============================================================================
/** A window holding a hosted plugin's own editor. */
class HostEditor::HostedWindow final : public juce::DocumentWindow
{
public:
    HostedWindow (juce::AudioProcessor& plugin, std::function<void (HostedWindow*)> closeCallback)
        : DocumentWindow (plugin.getName(), juce::Colours::darkgrey, DocumentWindow::closeButton),
          onClose (std::move (closeCallback))
    {
        setUsingNativeTitleBar (true);

        if (auto* editor = plugin.createEditorAndMakeActive())
            setContentOwned (editor, true);
        else
            setContentOwned (new juce::GenericAudioProcessorEditor (plugin), true);

        setResizable (false, false);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
    }

    void closeButtonPressed() override { onClose (this); }

private:
    std::function<void (HostedWindow*)> onClose;
};

//==============================================================================
HostEditor::HostEditor (HostProcessor& p)
    : AudioProcessorEditor (p), processor (p)
{
    addAndMakeVisible (loadButton);
    addAndMakeVisible (totalLabel);
    addAndMakeVisible (missingLabel);
    missingLabel.setColour (juce::Label::textColourId, juce::Colours::orange);
    loadButton.onClick = [this] { chooseAndLoadPlugin(); };

    // Hosted editors must close before their plugins are deleted (state restore, slot removal).
    processor.getChain().onBeforeSlotsRemoved = [this] { windows.clear(); };

    setResizable (true, true);
    setSize (720, 320);
    refreshSlots();
    startTimerHz (5);
}

HostEditor::~HostEditor()
{
    processor.getChain().onBeforeSlotsRemoved = nullptr;
    windows.clear();
}

void HostEditor::paint (juce::Graphics& g)
{
    g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));
}

void HostEditor::resized()
{
    auto r = getLocalBounds().reduced (8);
    auto top = r.removeFromTop (28);
    loadButton.setBounds (top.removeFromLeft (140));
    top.removeFromLeft (8);
    totalLabel.setBounds (top);

    r.removeFromTop (4);
    missingLabel.setBounds (r.removeFromTop (missingLabel.getText().isEmpty() ? 0 : 24));
    r.removeFromTop (4);

    for (auto& row : rows)
        row->setBounds (r.removeFromTop (32));
}

void HostEditor::timerCallback()
{
    refreshSlots();
}

void HostEditor::refreshSlots()
{
    const auto infos = processor.getChain().getSlotInfo();
    const auto sampleRate = processor.getSampleRate();

    if (processor.getChain().getChangeCount() != shownChangeCount)
    {
        rows.clear();

        for (size_t i = 0; i < infos.size(); ++i)
        {
            rows.push_back (std::make_unique<SlotRow> ([this, i] { openHostedEditor ((int) i); }));
            addAndMakeVisible (*rows.back());
        }

        shownChangeCount = processor.getChain().getChangeCount();

        const auto& missing = processor.getMissingPlugins();
        missingLabel.setText (missing.isEmpty() ? juce::String()
                                                : "Not installed or failed to load (kept as pass-through, settings saved): "
                                                      + missing.joinIntoString (", "),
                              juce::dontSendNotification);
        resized();
    }

    for (size_t i = 0; i < infos.size(); ++i)
        rows[i]->update (infos[i], sampleRate);

    totalLabel.setText ("Total latency reported to host: "
                            + samplesToText (processor.getChain().getTotalLatencySamples(), sampleRate),
                        juce::dontSendNotification);
}

void HostEditor::chooseAndLoadPlugin()
{
    chooser = std::make_unique<juce::FileChooser> ("Load a VST3 plugin", juce::File(), "*.vst3");

    chooser->launchAsync (juce::FileBrowserComponent::openMode
                              | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::canSelectDirectories,
                          [this] (const juce::FileChooser& fc)
                          {
                              const auto file = fc.getResult();

                              if (file == juce::File())
                                  return;

                              const auto result = processor.loadPlugin (file);

                              if (result.failed())
                                  juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                                          "Could not load plugin",
                                                                          result.getErrorMessage());
                              refreshSlots();
                          });
}

void HostEditor::openHostedEditor (int slotIndex)
{
    auto* slot = processor.getChain().getSlot (slotIndex);

    if (slot == nullptr || dynamic_cast<MissingPlugin*> (&slot->getHosted()) != nullptr)
        return;

    windows.push_back (std::make_unique<HostedWindow> (slot->getHosted(), [this] (HostedWindow* w)
    {
        std::erase_if (windows, [w] (const auto& p) { return p.get() == w; });
    }));
}

} // namespace pdc
