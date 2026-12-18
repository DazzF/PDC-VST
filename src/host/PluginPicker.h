#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

namespace pdc
{

/** Chooses a plugin from the scanned catalog: vendors first, or search by typing.

    Empty search lists vendors; clicking one lists its plugins. Typing lists every plugin whose name
    or vendor contains all the typed words. Up/Down move, Enter loads, Escape closes.
    See docs/decisions/0002. */
class PluginPicker final : public juce::Component,
                           private juce::ListBoxModel,
                           private juce::KeyListener
{
public:
    PluginPicker (juce::Array<juce::PluginDescription> plugins, bool scanning);

    std::function<void (const juce::PluginDescription&)> onChoose;
    std::function<void()> onOpenSettings, onClose;

    void resized() override;
    void paint (juce::Graphics&) override;
    void visibilityChanged() override;

private:
    struct Row
    {
        enum class Kind { message, settings, vendor, back, plugin };
        Kind kind;
        juce::String text, detail;
        int plugin = -1;
    };

    void rebuild();
    void activate (int row);
    bool isActionable (int row) const;

    int getNumRows() override                                    { return (int) rows.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void returnKeyPressed (int row) override                     { activate (row); }

    using juce::Component::keyPressed;
    bool keyPressed (const juce::KeyPress&, juce::Component*) override;

    const juce::Array<juce::PluginDescription> plugins;
    const bool scanning;
    juce::String vendor; // vendor being shown, empty for the vendor list
    std::vector<Row> rows;

    juce::TextEditor search;
    juce::ListBox list;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginPicker)
};

} // namespace pdc
