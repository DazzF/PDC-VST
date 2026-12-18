#include "host/PluginPicker.h"
#include "host/EditorStyle.h"
#include "host/PluginCatalog.h"

namespace pdc
{

PluginPicker::PluginPicker (juce::Array<juce::PluginDescription> p, bool isScanning)
    : plugins (std::move (p)), scanning (isScanning)
{
    search.setTextToShowWhenEmpty ("Search plug-ins", style::dimText);
    search.setColour (juce::TextEditor::backgroundColourId, style::pill);
    search.setColour (juce::TextEditor::textColourId, style::text);
    search.setColour (juce::TextEditor::outlineColourId, style::rule);
    search.setColour (juce::TextEditor::focusedOutlineColourId, style::accent);
    search.setFont (juce::FontOptions (15.0f));
    search.onTextChange = [this] { rebuild(); };
    search.onReturnKey  = [this] { activate (list.getSelectedRow()); };
    search.onEscapeKey  = [this] { if (onClose != nullptr) onClose(); };
    search.addKeyListener (this);

    list.setModel (this);
    list.setRowHeight (24);
    list.setColour (juce::ListBox::backgroundColourId, style::panel);
    list.setWantsKeyboardFocus (false);

    addAndMakeVisible (search);
    addAndMakeVisible (list);

    setSize (380, 420);
    rebuild();
}

void PluginPicker::paint (juce::Graphics& g)
{
    g.fillAll (style::background);
}

void PluginPicker::resized()
{
    auto r = getLocalBounds().reduced (6);
    search.setBounds (r.removeFromTop (28));
    r.removeFromTop (6);
    list.setBounds (r);
}

void PluginPicker::visibilityChanged()
{
    if (isShowing())
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<PluginPicker> (this)]
        {
            if (safe != nullptr)
                safe->search.grabKeyboardFocus();
        });
}

void PluginPicker::rebuild()
{
    rows.clear();
    const auto query = search.getText().trim();

    if (plugins.isEmpty())
    {
        rows.push_back ({ Row::Kind::message, scanning ? "Scanning for plug-ins..." : "No plug-ins scanned yet.", {} });
        rows.push_back ({ Row::Kind::settings, "Open Settings to scan", {} });
    }
    else if (query.isNotEmpty())
    {
        for (int i = 0; i < plugins.size(); ++i)
            if (PluginCatalog::matches (plugins.getReference (i), query))
                rows.push_back ({ Row::Kind::plugin, plugins.getReference (i).name,
                                  PluginCatalog::vendorOf (plugins.getReference (i)), i });

        if (rows.empty())
            rows.push_back ({ Row::Kind::message, "No plug-ins match \"" + query + "\"", {} });
    }
    else if (vendor.isNotEmpty())
    {
        rows.push_back ({ Row::Kind::back, juce::String::fromUTF8 ("\xe2\x80\xb9  All vendors"), vendor });

        for (int i = 0; i < plugins.size(); ++i)
            if (PluginCatalog::vendorOf (plugins.getReference (i)) == vendor)
                rows.push_back ({ Row::Kind::plugin, plugins.getReference (i).name, {}, i });
    }
    else
    {
        for (const auto& v : PluginCatalog::vendors (plugins))
        {
            int count = 0;

            for (const auto& d : plugins)
                if (PluginCatalog::vendorOf (d) == v)
                    ++count;

            rows.push_back ({ Row::Kind::vendor, v, juce::String (count) + juce::String::fromUTF8 ("  \xe2\x80\xba"), -1 });
        }
    }

    list.updateContent();
    list.repaint();

    // Select the first row Enter can act on (skipping "All vendors", so Enter loads a plugin).
    int first = -1;

    for (int i = 0; i < (int) rows.size() && first < 0; ++i)
        if (isActionable (i) && rows[(size_t) i].kind != Row::Kind::back)
            first = i;

    if (first >= 0) list.selectRow (first);
    else            list.deselectAllRows();
}

bool PluginPicker::isActionable (int row) const
{
    return juce::isPositiveAndBelow (row, (int) rows.size()) && rows[(size_t) row].kind != Row::Kind::message;
}

void PluginPicker::activate (int row)
{
    if (! isActionable (row))
        return;

    const auto r = rows[(size_t) row]; // copy: rebuild() replaces rows

    switch (r.kind)
    {
        case Row::Kind::vendor:   vendor = r.text; rebuild(); break;
        case Row::Kind::back:     vendor = {};     rebuild(); break;
        case Row::Kind::settings: if (onOpenSettings != nullptr) onOpenSettings(); break;
        case Row::Kind::plugin:   if (onChoose != nullptr) onChoose (plugins.getReference (r.plugin)); break;
        case Row::Kind::message:  break;
    }
}

void PluginPicker::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (! juce::isPositiveAndBelow (row, (int) rows.size()))
        return;

    const auto& r = rows[(size_t) row];
    auto area = juce::Rectangle<int> (0, 0, width, height).reduced (8, 0);

    if (selected && isActionable (row))
    {
        g.setColour (style::accent.withAlpha (0.25f));
        g.fillRect (0, 0, width, height);
    }

    const auto isLink = r.kind == Row::Kind::settings || r.kind == Row::Kind::back;
    g.setColour (r.kind == Row::Kind::message ? style::dimText : isLink ? style::accent : style::text);
    g.setFont (juce::FontOptions (15.0f, r.kind == Row::Kind::vendor ? juce::Font::bold : juce::Font::plain));

    if (r.detail.isNotEmpty() && r.kind != Row::Kind::back)
    {
        g.setColour (style::dimText);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (r.detail, area.removeFromRight (width / 3), juce::Justification::centredRight, true);
        g.setColour (r.kind == Row::Kind::message ? style::dimText : style::text);
        g.setFont (juce::FontOptions (15.0f, r.kind == Row::Kind::vendor ? juce::Font::bold : juce::Font::plain));
    }
    else if (r.kind == Row::Kind::back)
    {
        g.setColour (style::dimText);
        g.drawText (r.detail, area, juce::Justification::centredRight, true);
        g.setColour (style::accent);
    }

    g.drawText (r.text, area, juce::Justification::centredLeft, true);
}

void PluginPicker::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    activate (row);
}

bool PluginPicker::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    const auto step = key == juce::KeyPress::downKey ? 1 : key == juce::KeyPress::upKey ? -1 : 0;

    if (step == 0)
        return false;

    auto row = list.getSelectedRow();

    for (int i = 0; i < (int) rows.size(); ++i)
    {
        row = (row + step + (int) rows.size()) % (int) rows.size();

        if (isActionable (row))
            break;
    }

    list.selectRow (row);
    return true;
}

} // namespace pdc
