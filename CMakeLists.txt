cmake_minimum_required(VERSION 3.22)

# Universal binary on macOS (Apple Silicon + Intel). Both can be overridden on the
# command line, e.g. -DCMAKE_OSX_DEPLOYMENT_TARGET=10.14 for Mojave (JUCE supports 10.11+;
# the arm64 slice always requires macOS 11).
if(CMAKE_HOST_APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

project(LM1_FSK VERSION 1.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    # Static runtime so the VST3 doesn't need the VC++ redistributable
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# Use a local JUCE checkout with -DJUCE_DIR=/path/to/JUCE, otherwise download it.
set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (optional)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.6
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# Optional VST2 build: -DVST2_SDK_DIR=/path/to/vstsdk2.4 (must contain pluginterfaces/vst2.x).
# The SDK is Steinberg's licensed code: never commit it, and don't distribute VST2 builds
# without a Steinberg VST2 licence.
set(VST2_SDK_DIR "" CACHE PATH "Path to the VST 2.4 SDK (optional)")
set(LM1_FORMATS AU VST3 Standalone)
if(VST2_SDK_DIR)
    juce_set_vst2_sdk_path("${VST2_SDK_DIR}")
    list(APPEND LM1_FORMATS VST)
endif()

juce_add_plugin(LM1_FSK
    COMPANY_NAME "Deftaudio"
    COMPANY_WEBSITE "https://github.com/Deftaudio/Luma"
    BUNDLE_ID com.deftaudio.lm1fsk
    PLUGIN_MANUFACTURER_CODE Dfta
    PLUGIN_CODE Lm1F
    PRODUCT_NAME "LM-1 FSK Sync"
    DESCRIPTION "Tempo-locked FSK sync tone for the Linn LM-1 / Luma-1"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Generator Tools
    FORMATS ${LM1_FORMATS})

target_sources(LM1_FSK PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/FskEngine.cpp)

target_compile_definitions(LM1_FSK PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0)

target_link_libraries(LM1_FSK
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Offline test: renders the engine to WAV and checks the symbol timing.
add_executable(fsk_test tests/fsk_test.cpp Source/FskEngine.cpp)
target_include_directories(fsk_test PRIVATE Source)

# Optional: loads the built VST3/AU with a simulated DAW transport and renders WAVs.
option(LM1_BUILD_HOST_TEST "Build the plugin host test" OFF)
if(LM1_BUILD_HOST_TEST)
    juce_add_console_app(host_test PRODUCT_NAME "host_test")
    target_sources(host_test PRIVATE tests/host_test.cpp)
    target_compile_definitions(host_test PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_PLUGINHOST_AU=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(host_test PRIVATE juce::juce_audio_processors juce::juce_audio_formats
        juce::juce_recommended_config_flags)
    if(APPLE)
        target_link_libraries(host_test PRIVATE "-framework CoreAudioKit")
    endif()
endif()

# Optional: renders the editor to a PNG for the README (docs/screenshot.png).
option(LM1_BUILD_UI_SNAPSHOT "Build the editor screenshot tool" OFF)
if(LM1_BUILD_UI_SNAPSHOT)
    juce_add_console_app(ui_snapshot PRODUCT_NAME "ui_snapshot")
    target_sources(ui_snapshot PRIVATE tests/ui_snapshot.cpp
        Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/FskEngine.cpp)
    target_compile_definitions(ui_snapshot PRIVATE
        JucePlugin_Name="LM-1 FSK Sync" JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(ui_snapshot PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
