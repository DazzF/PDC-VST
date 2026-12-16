#include <juce_audio_processors/juce_audio_processors.h>

#include <iostream>

int main()
{
    // Message manager on this thread, so the graph rebuilds synchronously.
    juce::ScopedJuceInitialiser_GUI juceInit;

    juce::UnitTestRunner runner;
    runner.setAssertOnFailure (false);
    runner.runTestsInCategory ("PDC");

    int failures = 0, passes = 0;

    for (int i = 0; i < runner.getNumResults(); ++i)
    {
        const auto* result = runner.getResult (i);
        std::cout << (result->failures == 0 ? "  ok    " : "  FAIL  ")
                  << result->unitTestName << " / " << result->subcategoryName
                  << "  (" << result->passes << " checks)" << std::endl;

        for (const auto& message : result->messages)
            std::cout << "        " << message << std::endl;

        failures += result->failures;
        passes += result->passes;
    }

    std::cout << runner.getNumResults() << " tests, " << passes << " checks passed, "
              << failures << " failed" << std::endl;
    return failures == 0 ? 0 : 1;
}
