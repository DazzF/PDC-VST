#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <mutex>

namespace pdc
{

/** The plugins the user can load, found by scanning the standard VST3 folders.

    One per process, shared by every PDC instance through juce::SharedResourcePointer. The list is
    saved to the user's application data folder, so a scan is done once for every set and instance.
    Scans run on the message thread, one plugin file per timer tick: many plugins may only be loaded
    there, and a VST3 without a moduleinfo.json has to be loaded to be read. A dead-man's-pedal file
    makes a plugin that crashes the DAW during a scan be blacklisted on the next scan.
    See docs/decisions/0002.

    Call everything on the message thread.
*/
class PluginCatalog final : private juce::Timer
{
public:
    PluginCatalog();
    explicit PluginCatalog (const juce::File& folder); // for tests
    ~PluginCatalog() override;

    struct Status
    {
        bool scanning = false;
        float progress = 0.0f;          // 0..1 while scanning
        juce::String currentPlugin;     // being scanned
        int numPlugins = 0;
        int numFailed = 0;              // could not be read, or blacklisted after a crash
        juce::Time lastScan;            // zero if never scanned
    };

    /** Starts a scan of the standard VST3 folders, unless one is running. */
    void startScan();

    /** Scans the next plugin file; returns false once the scan has finished. Normally driven by
        the catalog's timer; tests call it directly. */
    bool scanNext();
    Status getStatus() const;

    /** Every known plugin except PDC itself, sorted by vendor then name. */
    juce::Array<juce::PluginDescription> getPlugins() const;

    /** Folder holding plugins.xml and the scan crash guard. */
    static juce::File getDefaultFolder();

    //==============================================================================
    /** True if every whitespace-separated word of query is in the plugin's name or vendor (any case). */
    static bool matches (const juce::PluginDescription&, const juce::String& query);

    /** The plugins matching query, in their original order. */
    static juce::Array<juce::PluginDescription> filter (const juce::Array<juce::PluginDescription>&, const juce::String& query);

    /** Vendor names in order of first appearance (pass a sorted list for sorted vendors). */
    static juce::StringArray vendors (const juce::Array<juce::PluginDescription>&);

    /** A plugin's vendor as shown to the user ("Unknown" if it gives none). */
    static juce::String vendorOf (const juce::PluginDescription&);

    /** Replaces the list (used by tests and after a scan). */
    void setPlugins (const juce::Array<juce::PluginDescription>&, int numFailed, juce::Time scanTime);

private:
    void timerCallback() override;
    void finishScan();
    void load();
    void save() const;

    const juce::File folder, listFile, pedalFile;

    mutable std::mutex lock;
    juce::Array<juce::PluginDescription> plugins;
    juce::StringArray blacklist;
    int failed = 0;
    juce::Time lastScan;
    bool scanning = false;
    float progress = 0.0f;
    juce::String current;

    juce::VST3PluginFormat format;
    std::unique_ptr<juce::KnownPluginList> found;
    std::unique_ptr<juce::PluginDirectoryScanner> scanner;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginCatalog)
};

} // namespace pdc
