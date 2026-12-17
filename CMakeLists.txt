cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
project(NOCTURNE VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

if(APPLE)
    set(NOCTURNE_FORMATS VST3 AU)
else()
    set(NOCTURNE_FORMATS VST3)
endif()

juce_add_plugin(Nocturne
    PRODUCT_NAME "NOCTURNE"
    COMPANY_NAME "VELOURS"
    COMPANY_WEBSITE "https://www.instagram.com/velourslabel"
    BUNDLE_ID "com.velours.nocturne"
    PLUGIN_MANUFACTURER_CODE Velr
    PLUGIN_CODE Noct
    FORMATS ${NOCTURNE_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Instrument Generator
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Nocturne PRIVATE
    Source/Engine/Theory.cpp
    Source/Engine/Generator.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PianoRollView.cpp
    Source/MidiExport.cpp)

target_compile_definitions(Nocturne PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Nocturne
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Console test for the music engine
add_executable(nocturne_engine_test tests/engine_test.cpp Source/Engine/Theory.cpp Source/Engine/Generator.cpp)

# Offline host test (optional, used in CI on Linux only)
option(NOCTURNE_HOST_TEST "Build the offline host test" OFF)
if(NOCTURNE_HOST_TEST)
    juce_add_console_app(nocturne_host_test PRODUCT_NAME "nocturne_host_test")
    target_sources(nocturne_host_test PRIVATE tests/host_test.cpp
        Source/Engine/Theory.cpp Source/Engine/Generator.cpp Source/PluginProcessor.cpp
        Source/PluginEditor.cpp Source/PianoRollView.cpp Source/MidiExport.cpp)
    target_compile_definitions(nocturne_host_test PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(nocturne_host_test PRIVATE juce::juce_audio_utils juce::juce_audio_processors)
endif()
