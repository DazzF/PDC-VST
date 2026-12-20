#include <juce_audio_processors/juce_audio_processors.h>

#include "host/PluginCatalog.h"

namespace pdc
{

namespace
{

juce::PluginDescription makePlugin (const juce::String& name, const juce::String& vendor)
{
    juce::PluginDescription d;
    d.name = name;
    d.manufacturerName = vendor;
    d.pluginFormatName = "VST3";
    d.fileOrIdentifier = "C:/VST3/" + name + ".vst3";
    d.uniqueId = name.hashCode();
    return d;
}

class PluginCatalogTests final : public juce::UnitTest
{
public:
    PluginCatalogTests() : juce::UnitTest ("Plugin catalog", "PDC") {}

    void runTest() override
    {
        const juce::Array<juce::PluginDescription> all {
            makePlugin ("Pro-MB", "FabFilter"), makePlugin ("Pro-Q 4", "FabFilter"),
            makePlugin ("ShaperBox 3", "Cableguys"), makePlugin ("Mystery", "") };

        beginTest ("search matches every word in name or vendor, any case");
        {
            expect (PluginCatalog::matches (all[0], "pro-mb"));
            expect (PluginCatalog::matches (all[0], "fab mb"));
            expect (PluginCatalog::matches (all[0], "  "));
            expect (! PluginCatalog::matches (all[0], "fab q"));
            expectEquals (PluginCatalog::filter (all, "pro").size(), 2);
            expectEquals (PluginCatalog::filter (all, "cable").size(), 1);
            expectEquals (PluginCatalog::filter (all, "unknown").size(), 1, "a plugin without a vendor is listed as Unknown");
        }

        beginTest ("plugins are sorted by vendor then name, and vendors listed once");
        {
            const auto folder = juce::File::createTempFile ("pdc-catalog");
            PluginCatalog catalog (folder, {});
            catalog.setPlugins ({ all[1], all[3], all[2], all[0] }, 0, {});
            const auto sorted = catalog.getPlugins();
            expectEquals (sorted[0].name, juce::String ("ShaperBox 3"));
            expectEquals (sorted[1].name, juce::String ("Pro-MB"));
            expectEquals (sorted[2].name, juce::String ("Pro-Q 4"));
            expectEquals (sorted[3].name, juce::String ("Mystery"));
            expect (PluginCatalog::vendors (sorted) == juce::StringArray { "Cableguys", "FabFilter", "Unknown" });
        }

        beginTest ("a new catalog with no saved list reports never scanned");
        {
            const auto folder = juce::File::createTempFile ("pdc-catalog");
            PluginCatalog catalog (folder, {});
            const auto s = catalog.getStatus();
            expect (! s.scanning);
            expectEquals (s.numPlugins, 0);
            expectEquals ((juce::int64) s.lastScan.toMilliseconds(), (juce::int64) 0);
        }

        beginTest ("instruments are not offered, and are counted");
        {
            auto synth = all[0];
            synth.name = "Synth";
            synth.isInstrument = true;

            const auto effects = PluginCatalog::effectsOnly ({ all[0], synth, all[1] });
            expectEquals (effects.size(), 2);
            expect (effects[0].name != "Synth" && effects[1].name != "Synth");

            const auto folder = juce::File::createTempFile ("pdc-catalog");
            PluginCatalog catalog (folder, {});
            catalog.setPlugins ({ all[0], synth, all[1] }, 0, {});
            expectEquals (catalog.getStatus().numPlugins, 3);
            expectEquals (catalog.getStatus().numInstruments, 1);
        }

        beginTest ("a plugin saved at another path is found by its ID, else by name and vendor");
        {
            auto here = all[1];                       // Pro-MB as installed on this computer
            here.pluginFormatName = "VST3";
            here.uniqueId = 0x1234;
            here.fileOrIdentifier = "/Library/Audio/Plug-Ins/VST3/FabFilter Pro-MB.vst3";

            auto saved = here;                        // as saved on Windows
            saved.fileOrIdentifier = "C:\\Program Files\\Common Files\\VST3\\FabFilter Pro-MB.vst3";

            auto other = all[0];
            other.pluginFormatName = "VST3";
            other.uniqueId = 0x9999;

            const juce::Array<juce::PluginDescription> installed { other, here };

            auto found = PluginCatalog::findIn (installed, saved);
            expect (found.has_value());
            expectEquals (found->fileOrIdentifier, here.fileOrIdentifier);

            auto savedWithoutId = saved;
            savedWithoutId.uniqueId = 0;
            found = PluginCatalog::findIn (installed, savedWithoutId);
            expect (found.has_value() && found->fileOrIdentifier == here.fileOrIdentifier, "falls back to name and vendor");

            auto notInstalled = saved;
            notInstalled.uniqueId = 0x5555;
            notInstalled.name = "Pro-L 2";
            expect (! PluginCatalog::findIn (installed, notInstalled).has_value());
        }

        beginTest ("without the scanner program a scan does not start");
        {
            const auto folder = juce::File::createTempFile ("pdc-catalog");
            PluginCatalog catalog (folder, folder.getChildFile ("no-such-scanner.exe"));
            expect (! catalog.startScan());
            expect (! catalog.getStatus().scanning);
            expect (! catalog.poll());
        }

        // Scans this machine's real VST3 folders. Off by default: set PDC_SCAN_TEST=1 to run it.
        if (juce::SystemStats::getEnvironmentVariable ("PDC_SCAN_TEST", {}).isNotEmpty())
        {
            beginTest ("scan the real VST3 folders, save, and load the list again");

            // PDC_SCANNER is the built PDCScanner; PDC_SCAN_FOLDER keeps the list between runs.
            const juce::File scanner (juce::SystemStats::getEnvironmentVariable ("PDC_SCANNER", {}));
            const auto keep = juce::SystemStats::getEnvironmentVariable ("PDC_SCAN_FOLDER", {});
            const auto folder = keep.isNotEmpty() ? juce::File (keep) : juce::File::createTempFile ("pdc-scan");
            {
                PluginCatalog catalog (folder, scanner);
                const auto startTime = juce::Time::getMillisecondCounter();
                expect (catalog.startScan(), "PDC_SCANNER names the scanner program");

                while (catalog.poll())
                    juce::Thread::sleep (20);

                logMessage ("Scan took " + juce::String ((juce::Time::getMillisecondCounter() - startTime) / 1000.0, 1) + " s");

                const auto s = catalog.getStatus();
                expect (! s.scanning);
                logMessage ("Found " + juce::String (s.numPlugins) + " plug-ins, " + juce::String (s.numFailed) + " could not be read");
                expect (s.numPlugins > 0);

                for (const auto& d : catalog.getPlugins())
                    logMessage ("  " + PluginCatalog::vendorOf (d) + " / " + d.name);
            }

            PluginCatalog reloaded (folder, {});
            expect (reloaded.getStatus().numPlugins > 0, "the list is saved and loaded");
            expect (reloaded.getStatus().lastScan.toMilliseconds() > 0);
            if (keep.isEmpty())
                folder.deleteRecursively();
        }
    }
};

static PluginCatalogTests pluginCatalogTests;

} // namespace

} // namespace pdc
