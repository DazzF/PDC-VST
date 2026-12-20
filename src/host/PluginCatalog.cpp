#include "host/PluginCatalog.h"

namespace pdc
{

namespace
{
    // PDC itself must not be offered: it cannot host itself.
   #ifdef JucePlugin_Name
    bool isSelf (const juce::PluginDescription& d)
    {
        return d.name == JucePlugin_Name && d.manufacturerName == JucePlugin_Manufacturer;
    }
   #else
    bool isSelf (const juce::PluginDescription&) { return false; }
   #endif

    juce::String sortKey (const juce::PluginDescription& d)
    {
        return PluginCatalog::vendorOf (d).toLowerCase() + "\x01" + d.name.toLowerCase();
    }
}

//==============================================================================
/** One PDC Scanner process reading one plugin file. */
struct PluginCatalog::Job
{
    juce::String file;
    juce::File output;
    juce::ChildProcess process;
    juce::uint32 started = 0;
};

namespace
{
    constexpr int maxJobs = 4;              // scanner processes at once
    constexpr juce::uint32 timeLimitMs = 60000; // a plugin taking longer than this has hung, or is waiting on a dialog
}

PluginCatalog::PluginCatalog() : PluginCatalog (getDefaultFolder(), getDefaultScanner()) {}

PluginCatalog::PluginCatalog (const juce::File& f, const juce::File& scanner)
    : folder (f),
      listFile (f.getChildFile ("plugins.xml")),
      scannerExe (scanner)
{
    load();
}

PluginCatalog::~PluginCatalog()
{
    stopTimer();

    for (auto& job : jobs)
    {
        job->process.kill();
        job->output.deleteFile();
    }
}

juce::File PluginCatalog::getDefaultFolder()
{
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    return base.getChildFile ("OTG").getChildFile ("PDC");
}

juce::File PluginCatalog::getDefaultScanner()
{
    // In a plugin this is the plugin's own binary, inside the bundle.
    const auto self = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
   #if JUCE_MAC
    return self.getParentDirectory().getSiblingFile ("Helpers")
               .getChildFile ("PDCScanner.app/Contents/MacOS/PDCScanner");
   #else
    return self.getSiblingFile ("PDCScanner.exe");
   #endif
}

//==============================================================================
bool PluginCatalog::matches (const juce::PluginDescription& d, const juce::String& query)
{
    const auto haystack = (d.name + " " + vendorOf (d)).toLowerCase();

    for (const auto& word : juce::StringArray::fromTokens (query.toLowerCase(), true))
        if (word.isNotEmpty() && ! haystack.contains (word))
            return false;

    return true;
}

juce::Array<juce::PluginDescription> PluginCatalog::filter (const juce::Array<juce::PluginDescription>& all,
                                                            const juce::String& query)
{
    juce::Array<juce::PluginDescription> result;

    for (const auto& d : all)
        if (matches (d, query))
            result.add (d);

    return result;
}

juce::Array<juce::PluginDescription> PluginCatalog::effectsOnly (const juce::Array<juce::PluginDescription>& all)
{
    juce::Array<juce::PluginDescription> result;

    for (const auto& d : all)
        if (! d.isInstrument)
            result.add (d);

    return result;
}

juce::StringArray PluginCatalog::vendors (const juce::Array<juce::PluginDescription>& all)
{
    juce::StringArray result;

    for (const auto& d : all)
        result.addIfNotAlreadyThere (vendorOf (d));

    return result;
}

juce::String PluginCatalog::vendorOf (const juce::PluginDescription& d)
{
    const auto v = d.manufacturerName.trim();
    return v.isEmpty() ? juce::String ("Unknown") : v;
}

std::optional<juce::PluginDescription> PluginCatalog::findIn (const juce::Array<juce::PluginDescription>& all,
                                                              const juce::PluginDescription& saved)
{
    if (saved.uniqueId != 0)
        for (const auto& d : all)
            if (d.pluginFormatName == saved.pluginFormatName && d.uniqueId == saved.uniqueId)
                return d;

    for (const auto& d : all)
        if (d.pluginFormatName == saved.pluginFormatName
             && d.name == saved.name
             && d.manufacturerName == saved.manufacturerName)
            return d;

    return std::nullopt;
}

std::optional<juce::PluginDescription> PluginCatalog::findInstalled (const juce::PluginDescription& saved) const
{
    return findIn (getPlugins(), saved);
}

//==============================================================================
void PluginCatalog::setPlugins (const juce::Array<juce::PluginDescription>& newPlugins, int numFailed, juce::Time scanTime)
{
    juce::Array<juce::PluginDescription> sorted;

    for (const auto& d : newPlugins)
        if (! isSelf (d))
            sorted.add (d);

    std::sort (sorted.begin(), sorted.end(),
               [] (const auto& a, const auto& b) { return sortKey (a) < sortKey (b); });

    std::lock_guard<std::mutex> g (lock);
    plugins = std::move (sorted);
    failed = numFailed;
    lastScan = scanTime;
}

juce::Array<juce::PluginDescription> PluginCatalog::getPlugins() const
{
    std::lock_guard<std::mutex> g (lock);
    return plugins;
}

PluginCatalog::Status PluginCatalog::getStatus() const
{
    std::lock_guard<std::mutex> g (lock);
    const auto numInstruments = plugins.size() - effectsOnly (plugins).size();
    return { scanning, progress, current, plugins.size(), numInstruments, failed, lastScan };
}

bool PluginCatalog::startScan()
{
    if (scanning)
        return true;

    if (! scannerExe.existsAsFile())
        return false;

    folder.createDirectory();
    folder.getChildFile ("scan-in-progress.txt").deleteFile(); // crash guard of the old in-process scan

    // Plugins already listed whose files have not changed since are kept, not read again.
    toScan.clear();
    found.clear();
    failedThisScan.clear();

    const auto previous = getPlugins();

    for (const auto& file : format.searchPathsForPlugins (format.getDefaultLocationsToSearch(), true, false))
    {
        juce::Array<juce::PluginDescription> kept;

        for (const auto& d : previous)
            if (d.fileOrIdentifier == file && ! format.pluginNeedsRescanning (d))
                kept.add (d);

        if (kept.isEmpty())
            toScan.add (file);
        else
            found.addArray (kept);
    }

    numToScan = toScan.size();
    numDone = 0;

    {
        std::lock_guard<std::mutex> g (lock);
        scanning = true;
        progress = 0.0f;
        current = {};
    }

    startTimer (20);
    return true;
}

void PluginCatalog::timerCallback()
{
    if (! poll())
        stopTimer();
}

bool PluginCatalog::poll()
{
    if (! scanning)
        return false;

    // Collect the helpers that have finished, or taken too long.
    for (auto it = jobs.begin(); it != jobs.end();)
    {
        auto& job = **it;

        if (job.process.isRunning())
        {
            if (juce::Time::getMillisecondCounter() - job.started < timeLimitMs)
            {
                ++it;
                continue;
            }

            job.process.kill();
        }

        finishJob (job);
        it = jobs.erase (it);
        ++numDone;
    }

    while ((int) jobs.size() < maxJobs && ! toScan.isEmpty())
    {
        const auto file = toScan[0];
        toScan.remove (0);

        if (! startJob (file))
        {
            failedThisScan.add (file);
            ++numDone;
        }
    }

    {
        std::lock_guard<std::mutex> g (lock);
        progress = numToScan > 0 ? (float) numDone / (float) numToScan : 1.0f;
        current = jobs.empty() ? juce::String() : juce::File (jobs.front()->file).getFileNameWithoutExtension();
    }

    if (! jobs.empty() || ! toScan.isEmpty())
        return true;

    finishScan();
    return false;
}

bool PluginCatalog::startJob (const juce::String& file)
{
    auto job = std::make_unique<Job>();
    job->file = file;
    job->output = juce::File::createTempFile (".pdcscan.xml");
    job->started = juce::Time::getMillisecondCounter();

    if (! job->process.start (juce::StringArray { scannerExe.getFullPathName(), "--scan", file,
                                                  job->output.getFullPathName() }, 0))
        return false;

    jobs.push_back (std::move (job));
    return true;
}

void PluginCatalog::finishJob (Job& job)
{
    const auto exitedCleanly = ! job.process.isRunning() && job.process.getExitCode() == 0;
    const auto xml = exitedCleanly ? juce::XmlDocument::parse (job.output) : nullptr;
    job.output.deleteFile();

    auto added = 0;

    if (xml != nullptr && xml->hasTagName ("PDCScan"))
    {
        for (auto* e : xml->getChildIterator())
        {
            juce::PluginDescription d;

            if (d.loadFromXml (*e))
            {
                found.add (d);
                ++added;
            }
        }
    }

    if (added == 0)
        failedThisScan.add (job.file);
}

void PluginCatalog::finishScan()
{
    setPlugins (found, failedThisScan.size(), juce::Time::getCurrentTime());
    found.clear();

    {
        std::lock_guard<std::mutex> g (lock);
        failedFiles = failedThisScan;
        scanning = false;
        progress = 1.0f;
        current = {};
    }

    save();
}

//==============================================================================
void PluginCatalog::load()
{
    const auto xml = juce::XmlDocument::parse (listFile);

    if (xml == nullptr || ! xml->hasTagName ("PDCPluginCatalog"))
        return;

    juce::KnownPluginList list;

    if (auto* known = xml->getChildByName ("KNOWNPLUGINS"))
        list.recreateFromXml (*known);

    juce::Array<juce::PluginDescription> types;

    for (const auto& t : list.getTypes())
        types.add (t);

    {
        std::lock_guard<std::mutex> g (lock);
        failedFiles = list.getBlacklistedFiles();
    }

    setPlugins (types, xml->getIntAttribute ("failed"),
                juce::Time (xml->getStringAttribute ("lastScan").getLargeIntValue()));
}

void PluginCatalog::save() const
{
    juce::KnownPluginList list;
    juce::XmlElement xml ("PDCPluginCatalog");

    {
        std::lock_guard<std::mutex> g (lock);

        for (const auto& d : plugins)
            list.addType (d);

        for (const auto& f : failedFiles) // kept for information: every rescan tries them again
            list.addToBlacklist (f);

        xml.setAttribute ("version", 1);
        xml.setAttribute ("lastScan", juce::String (lastScan.toMilliseconds()));
        xml.setAttribute ("failed", failed);
    }

    if (auto known = list.createXml())
        xml.addChildElement (known.release());

    folder.createDirectory();
    xml.writeTo (listFile);
}

} // namespace pdc
