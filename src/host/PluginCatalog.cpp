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

PluginCatalog::PluginCatalog() : PluginCatalog (getDefaultFolder()) {}

PluginCatalog::PluginCatalog (const juce::File& f)
    : folder (f),
      listFile (f.getChildFile ("plugins.xml")),
      pedalFile (f.getChildFile ("scan-in-progress.txt"))
{
    load();
}

PluginCatalog::~PluginCatalog()
{
    stopTimer();
}

juce::File PluginCatalog::getDefaultFolder()
{
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    return base.getChildFile ("OTG").getChildFile ("PDC");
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
    return { scanning, progress, current, plugins.size(), failed, lastScan };
}

void PluginCatalog::startScan()
{
    if (scanner != nullptr)
        return;

    folder.createDirectory();
    found = std::make_unique<juce::KnownPluginList>();

    {
        std::lock_guard<std::mutex> g (lock);

        for (const auto& b : blacklist)
            found->addToBlacklist (b);

        scanning = true;
        progress = 0.0f;
        current = {};
    }

    // The scanner blacklists anything left in the crash guard by a scan that crashed.
    scanner = std::make_unique<juce::PluginDirectoryScanner> (*found, format, format.getDefaultLocationsToSearch(),
                                                               true, pedalFile, false);
    {
        // Remember those at once: if another plugin crashes this scan, they must stay skipped.
        std::lock_guard<std::mutex> g (lock);
        blacklist = found->getBlacklistedFiles();
        current = scanner->getNextPluginFileThatWillBeScanned();
    }

    save();
    startTimer (10); // let the UI show "Scanning..." before the first plugin is loaded
}

void PluginCatalog::timerCallback()
{
    if (! scanNext())
        stopTimer();
}

bool PluginCatalog::scanNext()
{
    if (scanner == nullptr)
        return false;

    juce::String name;
    const auto more = scanner->scanNextFile (true, name);

    {
        std::lock_guard<std::mutex> g (lock);
        progress = scanner->getProgress();
        current = more ? scanner->getNextPluginFileThatWillBeScanned() : juce::String();
    }

    if (! more)
        finishScan();

    return more;
}

void PluginCatalog::finishScan()
{
    const auto numFailed = scanner->getFailedFiles().size();
    scanner.reset(); // tells the list the scan is finished

    juce::Array<juce::PluginDescription> types;

    for (const auto& t : found->getTypes())
        types.add (t);

    const auto newBlacklist = found->getBlacklistedFiles();
    found.reset();

    setPlugins (types, numFailed + newBlacklist.size(), juce::Time::getCurrentTime());

    {
        std::lock_guard<std::mutex> g (lock);
        blacklist = newBlacklist;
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
        blacklist = list.getBlacklistedFiles();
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

        for (const auto& b : blacklist)
            list.addToBlacklist (b);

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
