#include "host/PluginEditor.h"
#include "host/MissingPlugin.h"
#include "host/PluginPicker.h"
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
/** One row per hosted plugin: drag handle, bypass, name and timing, Edit and Remove.
    Rows are drop targets: dropping a row on another moves it to that position. */
class HostEditor::SlotRow final : public juce::Component,
                                  public juce::DragAndDropTarget
{
public:
    struct Callbacks
    {
        std::function<void()> edit, remove;
        std::function<void (bool)> setBypassed;
        std::function<void (int from, int to)> move;
    };

    SlotRow (int slotIndex, Callbacks cb)
        : index (slotIndex), callbacks (std::move (cb))
    {
        handle.setText (juce::String::fromUTF8 ("\xe2\x89\xa1"), juce::dontSendNotification); // "≡"
        handle.setJustificationType (juce::Justification::centred);
        handle.setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        handle.setTooltip ("Drag to reorder");
        handle.addMouseListener (this, false);

        activeToggle.setButtonText ("On");
        activeToggle.setTooltip ("Off bypasses the plugin but keeps its latency, so timing does not change");
        activeToggle.onClick = [this] { callbacks.setBypassed (! activeToggle.getToggleState()); };

        editButton.onClick   = [this] { callbacks.edit(); };
        removeButton.onClick = [this] { callbacks.remove(); };

        for (auto* c : std::initializer_list<juce::Component*> { &handle, &activeToggle, &text, &editButton, &removeButton })
            addAndMakeVisible (c);
    }

    void update (const Chain::SlotInfo& info, double sampleRate)
    {
        activeToggle.setToggleState (! info.bypassed, juce::dontSendNotification);
        text.setText (info.name
                        + "   latency " + samplesToText (info.latencySamples, sampleRate)
                        + "   sidechain/MIDI delay " + samplesToText (info.inputOffsetSamples, sampleRate)
                        + "   song position -" + samplesToText (info.inputOffsetSamples, sampleRate),
                      juce::dontSendNotification);
        text.setAlpha (info.bypassed ? 0.5f : 1.0f);
    }

    void paint (juce::Graphics& g) override
    {
        if (dropHighlight)
        {
            g.setColour (findColour (juce::TextButton::buttonOnColourId));
            g.drawRect (getLocalBounds(), 2);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (4);
        handle.setBounds (r.removeFromLeft (24));
        activeToggle.setBounds (r.removeFromLeft (52));
        removeButton.setBounds (r.removeFromRight (70));
        r.removeFromRight (4);
        editButton.setBounds (r.removeFromRight (50));
        text.setBounds (r);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.eventComponent != &handle)
            return;

        if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
            if (! container->isDragAndDropActive())
                container->startDragging (index, this);
    }

    bool isInterestedInDragSource (const SourceDetails& details) override
    {
        return details.description.isInt() && (int) details.description != index;
    }

    void itemDragEnter (const SourceDetails&) override  { setHighlight (true); }

    void itemDragMove (const SourceDetails& details) override
    {
        // Scroll the list when dragging near its top or bottom edge.
        if (auto* view = findParentComponentOfClass<juce::Viewport>())
        {
            const auto pos = view->getLocalPoint (this, details.localPosition);
            view->autoScroll (pos.x, pos.y, 24, 8);
        }
    }
    void itemDragExit (const SourceDetails&) override   { setHighlight (false); }

    void itemDropped (const SourceDetails& details) override
    {
        setHighlight (false);
        callbacks.move ((int) details.description, index);
    }

private:
    void setHighlight (bool shouldHighlight)
    {
        dropHighlight = shouldHighlight;
        repaint();
    }

    const int index;
    Callbacks callbacks;
    juce::Label handle, text;
    juce::ToggleButton activeToggle;
    juce::TextButton editButton { "Edit" }, removeButton { "Remove" };
    bool dropHighlight = false;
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
    : AudioProcessorEditor (p), hostProcessor (p), settingsPage (p.getCatalog())
{
    addAndMakeVisible (loadButton);
    addAndMakeVisible (totalLabel);
    addAndMakeVisible (missingLabel);
    rowsView.setViewedComponent (&rowsContent, false);
    rowsView.setScrollBarsShown (true, false); // vertical only, shown when needed
    addAndMakeVisible (rowsView);
    missingLabel.setColour (juce::Label::textColourId, juce::Colours::orange);
    loadButton.onClick = [this] { showPluginPicker(); };

    auto makeGear = [] (juce::Colour colour)
    {
        auto d = std::make_unique<juce::DrawablePath>();
        d->setPath (style::makeGearPath());
        d->setFill (colour);
        return d;
    };
    const auto normal = makeGear (style::text), over = makeGear (style::accent);
    settingsButton.setImages (normal.get(), over.get(), over.get());
    settingsButton.setTooltip ("Settings");
    settingsButton.onClick = [this] { showSettings (true); };
    addAndMakeVisible (settingsButton);

    settingsPage.onDone = [this] { showSettings (false); };
    addChildComponent (settingsPage);

    // Hosted editors must close before their plugins are deleted (state restore, slot removal).
    hostProcessor.getChain().onBeforeSlotsRemoved = [this] { windows.clear(); };

    setResizable (true, true);
    // Smallest size that still shows the top bar, a readable row and a few rows of the chain.
    setResizeLimits (640, 220, 4096, 4096);
    setSize (820, 420);
    refreshSlots();
    startTimerHz (5);
}

HostEditor::~HostEditor()
{
    if (pickerBox != nullptr)
        pickerBox->dismiss();

    hostProcessor.getChain().onBeforeSlotsRemoved = nullptr;
    windows.clear();
}

void HostEditor::paint (juce::Graphics& g)
{
    g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));
}

void HostEditor::resized()
{
    settingsPage.setBounds (getLocalBounds());

    auto r = getLocalBounds().reduced (8);
    auto top = r.removeFromTop (28);
    settingsButton.setBounds (top.removeFromRight (28).reduced (3));
    top.removeFromRight (8);
    loadButton.setBounds (top.removeFromLeft (140));
    top.removeFromLeft (8);
    totalLabel.setBounds (top);

    r.removeFromTop (4);
    missingLabel.setBounds (r.removeFromTop (missingLabel.getText().isEmpty() ? 0 : 24));
    r.removeFromTop (4);

    rowsView.setBounds (r);
    layoutRows();
}

void HostEditor::layoutRows()
{
    // Leave room for the scroll bar only when it is needed.
    const auto contentHeight = (int) rows.size() * rowHeight;
    const auto scrollBar = contentHeight > rowsView.getHeight() ? rowsView.getScrollBarThickness() : 0;
    rowsContent.setSize (juce::jmax (0, rowsView.getWidth() - scrollBar), contentHeight);

    for (size_t i = 0; i < rows.size(); ++i)
        rows[i]->setBounds (0, (int) i * rowHeight, rowsContent.getWidth(), rowHeight);
}

void HostEditor::timerCallback()
{
    refreshSlots();
}

void HostEditor::refreshSlots()
{
    const auto infos = hostProcessor.getChain().getSlotInfo();
    const auto sampleRate = hostProcessor.getSampleRate();

    if (hostProcessor.getChain().getChangeCount() != shownChangeCount)
    {
        const auto added = infos.size() > rows.size() && shownChangeCount >= 0;
        rows.clear();

        for (size_t i = 0; i < infos.size(); ++i)
        {
            const auto index = (int) i;
            auto& chain = hostProcessor.getChain();

            SlotRow::Callbacks callbacks;
            callbacks.edit        = [this, index] { openHostedEditor (index); };
            callbacks.remove      = [this, &chain, index] { chain.removeSlot (index); postRefresh(); };
            callbacks.setBypassed = [this, &chain, index] (bool b) { chain.setSlotBypassed (index, b); postRefresh(); };
            callbacks.move        = [this, &chain] (int from, int to) { chain.moveSlot (from, to); postRefresh(); };

            rows.push_back (std::make_unique<SlotRow> (index, std::move (callbacks)));
            rowsContent.addAndMakeVisible (*rows.back());
        }

        shownChangeCount = hostProcessor.getChain().getChangeCount();

        const auto& missing = hostProcessor.getMissingPlugins();
        missingLabel.setText (missing.isEmpty() ? juce::String()
                                                : "Not installed or failed to load (kept as pass-through, settings saved): "
                                                      + missing.joinIntoString (", "),
                              juce::dontSendNotification);
        resized();

        // Show a newly added plugin, which goes at the end of the chain.
        if (added)
            rowsView.setViewPosition (0, juce::jmax (0, rowsContent.getHeight() - rowsView.getHeight()));
    }

    for (size_t i = 0; i < infos.size(); ++i)
        rows[i]->update (infos[i], sampleRate);

    totalLabel.setText ("Total latency reported to host: "
                            + samplesToText (hostProcessor.getChain().getTotalLatencySamples(), sampleRate),
                        juce::dontSendNotification);
}

void HostEditor::postRefresh()
{
    juce::MessageManager::callAsync ([safeThis = juce::Component::SafePointer<HostEditor> (this)]
    {
        if (safeThis != nullptr)
            safeThis->refreshSlots();
    });
}

void HostEditor::showPluginPicker()
{
    if (pickerBox != nullptr)
        return;

    auto& catalog = hostProcessor.getCatalog();
    auto picker = std::make_unique<PluginPicker> (PluginCatalog::effectsOnly (catalog.getPlugins()), catalog.getStatus().scanning);
    picker->setSize (380, juce::jlimit (160, 420, getHeight() - 50));

    auto close = [this]
    {
        if (pickerBox != nullptr)
            pickerBox->dismiss();
    };

    picker->onClose = close;
    picker->onOpenSettings = [this, close] { close(); showSettings (true); };
    picker->onChoose = [this, close] (const juce::PluginDescription& description)
    {
        close();

        // Load after the picker has gone, so a slow plugin does not hold the menu open.
        juce::MessageManager::callAsync ([safeThis = juce::Component::SafePointer<HostEditor> (this), description]
        {
            if (safeThis == nullptr)
                return;

            const auto result = safeThis->hostProcessor.loadPlugin (description);

            if (result.failed())
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                        "Could not load plugin",
                                                        result.getErrorMessage());
            safeThis->refreshSlots();
        });
    };

    pickerBox = &juce::CallOutBox::launchAsynchronously (std::move (picker), loadButton.getBounds(), this);
}

void HostEditor::showSettings (bool shouldShow)
{
    settingsPage.setVisible (shouldShow);

    if (shouldShow)
        settingsPage.toFront (false);
}

void HostEditor::openHostedEditor (int slotIndex)
{
    auto* slot = hostProcessor.getChain().getSlot (slotIndex);

    if (slot == nullptr || dynamic_cast<MissingPlugin*> (&slot->getHosted()) != nullptr)
        return;

    windows.push_back (std::make_unique<HostedWindow> (slot->getHosted(), [this] (HostedWindow* w)
    {
        std::erase_if (windows, [w] (const auto& p) { return p.get() == w; });
    }));
}

} // namespace pdc
