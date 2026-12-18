// PDC Scanner: reads one plugin file for PDC, in a process of its own.
//
//   PDCScanner --scan <plugin file> <output xml>
//
// Loading a plugin to read it can crash, hang or pop up a dialog. Doing it here means a bad plugin
// takes down this process, not the DAW. PDC starts one of these per plugin file, waits for it with
// a time limit and reads the output; no output, or a non-zero exit code, means the file failed.
// The output is <PDCScan> holding one <PLUGIN> per plugin type found (juce::PluginDescription XML).
// See docs/decisions/0002.

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_events/juce_events.h>

namespace
{
    enum ExitCode
    {
        found = 0,
        badArguments = 2,
        nothingFound = 3,
        couldNotWrite = 4
    };

    int scan (const juce::String& pluginFile, const juce::File& output)
    {
        juce::VST3PluginFormat format;
        juce::OwnedArray<juce::PluginDescription> types;
        format.findAllTypesForFile (types, pluginFile);

        if (types.isEmpty())
            return nothingFound;

        juce::XmlElement xml ("PDCScan");

        for (auto* d : types)
            xml.addChildElement (d->createXml().release());

        output.deleteFile();
        return xml.writeTo (output) ? found : couldNotWrite;
    }
}

class ScannerApplication final : public juce::JUCEApplicationBase
{
public:
    const juce::String getApplicationName() override    { return "PDC Scanner"; }
    const juce::String getApplicationVersion() override { return "1"; }
    bool moreThanOneInstanceAllowed() override          { return true; }
    void anotherInstanceStarted (const juce::String&) override {}
    void suspended() override {}
    void resumed() override {}
    void systemRequestedQuit() override { quit(); }
    void unhandledException (const std::exception*, const juce::String&, int) override {}
    void shutdown() override {}

    void initialise (const juce::String&) override
    {
        const auto args = getCommandLineParameterArray();

        if (args.size() != 3 || args[0] != "--scan")
        {
            setApplicationReturnValue (badArguments);
            quit();
            return;
        }

        // Scan once the message loop is running: some plugins post messages while they load.
        juce::MessageManager::callAsync ([this, args]
        {
            setApplicationReturnValue (scan (args[1], juce::File (args[2])));
            quit();
        });
    }
};

START_JUCE_APPLICATION (ScannerApplication)
