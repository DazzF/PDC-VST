cmake_minimum_required(VERSION 3.22)

# Universal binary on macOS; ignored on other platforms. Must be set before project().
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

project(PDC_VST VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(PDC_BUILD_TESTS "Build the unit tests" ON)
set(PDC_JUCE_VERSION "8.0.13" CACHE STRING "JUCE tag to download when PDC_JUCE_DIR is empty")
set(PDC_JUCE_DIR "" CACHE PATH "Local JUCE checkout. Leave empty to download JUCE ${PDC_JUCE_VERSION}.")

if(PDC_JUCE_DIR)
    add_subdirectory("${PDC_JUCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        ${PDC_JUCE_VERSION}
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# Timing and chain code shared by the plugin and the tests. An INTERFACE library,
# so the sources compile inside each target alongside that target's JUCE modules.
add_library(pdc_core INTERFACE)
target_sources(pdc_core INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/src/host/SlotProcessor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/host/Chain.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/host/ChainState.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/host/PluginCatalog.cpp")
target_include_directories(pdc_core INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/src")

juce_add_plugin(PdcHost
    COMPANY_NAME             "OTG"
    # Keep these two codes: they form the VST3 class ID that saved Live sets refer to.
    PLUGIN_MANUFACTURER_CODE Pdcv
    PLUGIN_CODE              Pdch
    FORMATS                  VST3
    PRODUCT_NAME             "PDC"
    IS_SYNTH                 FALSE
    NEEDS_MIDI_INPUT         TRUE
    NEEDS_MIDI_OUTPUT        FALSE
    IS_MIDI_EFFECT           FALSE
    VST3_CATEGORIES          Fx
    COPY_PLUGIN_AFTER_BUILD  FALSE)

target_sources(PdcHost PRIVATE
    src/host/PluginProcessor.cpp
    src/host/PluginEditor.cpp
    src/host/EditorStyle.cpp
    src/host/SettingsPage.cpp
    src/host/PluginPicker.cpp)

target_compile_definitions(PdcHost PUBLIC
    JUCE_PLUGINHOST_VST3=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(PdcHost
    PRIVATE
        pdc_core
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(PDC_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
