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

# PDC Scanner: reads one plugin file in a process of its own, so a plugin that crashes while
# being scanned takes down the scanner rather than the DAW. It ships inside PDC.vst3.
juce_add_gui_app(PdcScanner
    COMPANY_NAME "OTG"
    PRODUCT_NAME "PDCScanner"
    BUNDLE_ID    "com.otg.pdc.scanner"
    PLIST_TO_MERGE "<plist><dict><key>LSUIElement</key><true/></dict></plist>")

target_sources(PdcScanner PRIVATE src/scanner/ScannerMain.cpp)

target_compile_definitions(PdcScanner PRIVATE
    JUCE_PLUGINHOST_VST3=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

target_link_libraries(PdcScanner
    PRIVATE
        juce::juce_audio_processors
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# Put the scanner in the bundle: beside the plugin binary on Windows, in Contents/Helpers on macOS.
add_dependencies(PdcHost_VST3 PdcScanner)
if(APPLE)
    set(PDC_CODESIGN_IDENTITY "-" CACHE STRING "codesign identity for the macOS bundle; - signs ad hoc")
    add_custom_command(TARGET PdcHost_VST3 POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_BUNDLE_DIR:PdcHost_VST3>/Contents/Helpers"
        COMMAND "${CMAKE_COMMAND}" -E copy_directory "$<TARGET_BUNDLE_DIR:PdcScanner>"
                "$<TARGET_BUNDLE_DIR:PdcHost_VST3>/Contents/Helpers/$<TARGET_BUNDLE_DIR_NAME:PdcScanner>"
        # Adding the helper breaks the bundle's signature, and macOS on Apple silicon only loads
        # signed code: sign the helper, then the bundle around it (ad hoc; set PDC_CODESIGN_IDENTITY
        # to a Developer ID for a release).
        COMMAND codesign --force --timestamp=none -s "${PDC_CODESIGN_IDENTITY}"
                "$<TARGET_BUNDLE_DIR:PdcHost_VST3>/Contents/Helpers/$<TARGET_BUNDLE_DIR_NAME:PdcScanner>"
        COMMAND codesign --force --timestamp=none -s "${PDC_CODESIGN_IDENTITY}" "$<TARGET_BUNDLE_DIR:PdcHost_VST3>"
        VERBATIM)
else()
    add_custom_command(TARGET PdcHost_VST3 POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:PdcScanner>" "$<TARGET_FILE_DIR:PdcHost_VST3>"
        VERBATIM)
endif()

if(PDC_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
