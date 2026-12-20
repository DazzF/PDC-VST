#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>
#include <mutex>
#include <optional>
#include <vector>

namespace pdc
{

/** The plugins the user can load, found by scanning the standard VST3 folders.

    One per process, shared by every PDC instance through juce::SharedResourcePointer. The list is
    saved to the user's application data folder, so a scan is done once for every set and instance.

    Each plugin file is read by PDC Scanner, a helper program shipped in PDC.vst3, in a process of
    its own: a plugin that crashes or hangs while it is read takes down only the helper, and the file
    is counted as failed. A few helpers run at once; a timer starts them and collects their results,
    so the message thread never waits on a plugin. Files already in the list and unchanged since are
    not read again. See docs/decisions/0002.

    Call everything on the message thread.
*/
class PluginCatalog final : private juce::Timer
{
public:
    PluginCatalog();
    PluginCatalog (const juce::File& folder, const juce::File& scannerExecutable); // for tests
    ~PluginCatalog() override;

    struct Status
    {
        bool scanning = false;
        float progress = 0.0f;          // 0..1 while scanning
        juce::String currentPlugin;     // being scanned
        int numPlugins = 0;
        int numInstruments = 0;         // of numPlugins; not offered, as PDC hosts effects
        int numFailed = 0;              // files that could not be read
        juce::Time lastScan;            // zero if never scanned
    };

    /** Starts a scan of the standard VST3 folders, unless one is running. Returns false if the
        scanner program is missing, in which case nothing is scanned. */
    bool startScan();

    /** Starts and collects scanner processes; returns false once the scan has finished. Normally
        driven by the catalog's timer; tests call it directly. */
    bool poll();

    Status getStatus() const;

    /** Every known plugin except PDC itself, sorted by vendor then name. */
    juce::Array<juce::PluginDescription> getPlugins() const;

    /** The installed plugin that a saved description refers to, when the saved file is not
        there: same plugin ID (the same on every OS), else same name, vendor and format. Lets a
        set saved on another computer or OS, or before a plugin moved, find the plugin again. */
    std::optional<juce::PluginDescription> findInstalled (const juce::PluginDescription& saved) const;
    static std::optional<juce::PluginDescription> findIn (const juce::Array<juce::PluginDescription>&,
                                                          const juce::PluginDescription& saved);

    /** Folder holding plugins.xml. */
    static juce::File getDefaultFolder();

    /** Where PDC Scanner is: inside the bundle this code was loaded from. */
    static juce::File getDefaultScanner();

    //==============================================================================
    /** True if every whitespace-separated word of query is in the plugin's name or vendor (any case). */
    static bool matches (const juce::PluginDescription&, const juce::String& query);

    /** The plugins that are not instruments: PDC hosts a chain of effects. */
    static juce::Array<juce::PluginDescription> effectsOnly (const juce::Array<juce::PluginDescription>&);

    /** The plugins matching query, in their original order. */
    static juce::Array<juce::PluginDescription> filter (const juce::Array<juce::PluginDescription>&, const juce::String& query);

    /** Vendor names in order of first appearance (pass a sorted list for sorted vendors). */
    static juce::StringArray vendors (const juce::Array<juce::PluginDescription>&);

    /** A plugin's vendor as shown to the user ("Unknown" if it gives none). */
    static juce::String vendorOf (const juce::PluginDescription&);

    /** Replaces the list (used by tests and after a scan). */
    void setPlugins (const juce::Array<juce::PluginDescription>&, int numFailed, juce::Time scanTime);

private:
    struct Job;

    void timerCallback() override;
    bool startJob (const juce::String& file);
    void finishJob (Job&);
    void finishScan();
    void load();
    void save() const;

    const juce::File folder, listFile, scannerExe;

    mutable std::mutex lock;
    juce::Array<juce::PluginDescription> plugins;
    juce::StringArray failedFiles;
    int failed = 0;
    juce::Time lastScan;
    bool scanning = false;
    float progress = 0.0f;
    juce::String current;

    // The scan in progress.
    juce::VST3PluginFormat format;
    juce::StringArray toScan;
    int numToScan = 0, numDone = 0;
    juce::Array<juce::PluginDescription> found;
    juce::StringArray failedThisScan;
    std::vector<std::unique_ptr<Job>> jobs;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginCatalog)
};

} // namespace pdc
