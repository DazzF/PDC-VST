#include "host/SettingsPage.h"

namespace pdc
{

SettingsPage::SettingsPage (PluginCatalog& c) : catalog (c)
{
    title.setText ("Settings", juce::dontSendNotification);
    title.setFont (juce::FontOptions (18.0f, juce::Font::bold));

    sectionTitle.setText ("Plug-In Sources", juce::dontSendNotification);
    sectionTitle.setFont (juce::FontOptions (15.0f, juce::Font::bold));

    rescanLabel.setText ("Rescan Plug-Ins", juce::dontSendNotification);
    rescanLabel.setFont (juce::FontOptions (15.0f));

    status.setFont (juce::FontOptions (13.0f));
    status.setColour (juce::Label::textColourId, style::dimText);
    status.setJustificationType (juce::Justification::topLeft);

    for (auto* l : { &title, &sectionTitle, &rescanLabel })
        l->setColour (juce::Label::textColourId, style::text);

    rescanButton.setLookAndFeel (&pills);
    rescanButton.setTooltip ("Scan the standard VST3 folders for plug-ins");
    rescanButton.onClick = [this] { scannerMissing = ! catalog.startScan(); updateStatus(); };

    doneButton.setLookAndFeel (&pills);
    doneButton.onClick = [this] { if (onDone != nullptr) onDone(); };

    for (auto* comp : std::initializer_list<juce::Component*> { &title, &sectionTitle, &rescanLabel, &status, &rescanButton, &doneButton })
        addAndMakeVisible (comp);

    updateStatus();
}

SettingsPage::~SettingsPage()
{
    rescanButton.setLookAndFeel (nullptr);
    doneButton.setLookAndFeel (nullptr);
}

void SettingsPage::paint (juce::Graphics& g)
{
    g.fillAll (style::background);
    g.setColour (style::rule);
    g.fillRect (sectionRule);
}

void SettingsPage::resized()
{
    auto r = getLocalBounds().reduced (16, 12);

    auto header = r.removeFromTop (30);
    doneButton.setBounds (header.removeFromRight (80).withSizeKeepingCentre (80, 24));
    title.setBounds (header);

    r.removeFromTop (12);
    auto section = r.removeFromTop (24);
    sectionTitle.setBounds (section.removeFromLeft (juce::roundToInt (juce::GlyphArrangement::getStringWidth (sectionTitle.getFont(), sectionTitle.getText())) + 16));
    sectionRule = section.withSizeKeepingCentre (section.getWidth(), 1);

    r.removeFromTop (8);
    auto row = r.removeFromTop (28);
    rescanButton.setBounds (row.removeFromRight (90).withSizeKeepingCentre (90, 22));
    rescanLabel.setBounds (row);

    status.setBounds (r.removeFromTop (44));
}

void SettingsPage::visibilityChanged()
{
    if (isVisible())
    {
        updateStatus();
        startTimerHz (8);
    }
    else
    {
        stopTimer();
    }
}

void SettingsPage::timerCallback()
{
    updateStatus();
}

void SettingsPage::updateStatus()
{
    const auto s = catalog.getStatus();

    rescanButton.setEnabled (! s.scanning);
    rescanButton.setButtonText (s.scanning ? "Scanning..." : "Rescan");

    juce::String text;

    if (scannerMissing)
    {
        text << "Can't scan: PDCScanner is missing from the PDC plug-in. Reinstall PDC.";
    }
    else if (s.scanning)
    {
        text << "Scanning VST3 plug-ins: " << juce::roundToInt (s.progress * 100.0f) << "%";

        if (s.currentPlugin.isNotEmpty())
            text << "\n" << s.currentPlugin;
    }
    else if (s.lastScan.toMilliseconds() == 0)
    {
        text << "Not scanned yet. Click Rescan to find your VST3 plug-ins.";
    }
    else
    {
        const auto numEffects = s.numPlugins - s.numInstruments;
        text << "Found " << numEffects << " VST3 effect" << (numEffects == 1 ? "" : "s");

        juce::StringArray notes;

        if (s.numInstruments > 0)
            notes.add (juce::String (s.numInstruments) + " instrument" + (s.numInstruments == 1 ? "" : "s") + " not shown");

        if (s.numFailed > 0)
            notes.add (juce::String (s.numFailed) + " could not be read");

        if (! notes.isEmpty())
            text << " (" << notes.joinIntoString (", ") << ")";

        text << "\nLast scan " << s.lastScan.formatted ("%d %b %Y %H:%M");
    }

    status.setText (text, juce::dontSendNotification);
}

} // namespace pdc
