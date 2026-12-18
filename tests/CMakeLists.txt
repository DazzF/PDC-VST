juce_add_console_app(PdcTests PRODUCT_NAME "PDC Tests")

target_sources(PdcTests PRIVATE
    Main.cpp
    ShiftedPlayHeadTests.cpp
    MidiDelayQueueTests.cpp
    ChainTimingTests.cpp
    ChainStateTests.cpp
    PluginCatalogTests.cpp)

target_compile_definitions(PdcTests PRIVATE
    JUCE_PLUGINHOST_VST3=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

target_link_libraries(PdcTests
    PRIVATE
        pdc_core
        juce::juce_audio_processors
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

add_test(NAME PdcTests COMMAND PdcTests)
