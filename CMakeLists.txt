cmake_minimum_required(VERSION 3.22)

project(MALAKITE_BLENDER VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Universal binary (Apple Silicon + Intel) on macOS
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "" FORCE)
endif()

# ---------------------------------------------------------------------------
# JUCE: downloaded automatically. To use a local copy instead, configure with
#   -DFETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE
# ---------------------------------------------------------------------------
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

option(MALAKITE_BUILD_TESTS "Build the headless smoke test" OFF)

set(MALAKITE_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND MALAKITE_FORMATS AU)
endif()

juce_add_plugin(MalakiteBlender
    COMPANY_NAME                "Malakite"
    PRODUCT_NAME                "Blender"
    BUNDLE_ID                   "com.malakite.blender"
    PLUGIN_MANUFACTURER_CODE    Mlkt
    PLUGIN_CODE                 MkBl
    FORMATS                     ${MALAKITE_FORMATS}
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Instrument Sampler
    AU_MAIN_TYPE                kAudioUnitType_MusicDevice
    MICROPHONE_PERMISSION_ENABLED FALSE)

juce_add_binary_data(MalakiteBlenderAssets
    SOURCES Resources/header_blender.jpg)

target_sources(MalakiteBlender PRIVATE
    Source/SampleData.cpp
    Source/FusionVoice.cpp
    Source/PluginProcessor.cpp
    Source/MalakiteLookAndFeel.cpp
    Source/SlotPanel.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(MalakiteBlender PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_FLAC=1
    JUCE_USE_OGGVORBIS=1
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(MalakiteBlender
    PRIVATE
        MalakiteBlenderAssets
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Headless smoke test (Linux CI / developer use)
# ---------------------------------------------------------------------------
if(MALAKITE_BUILD_TESTS)
    juce_add_console_app(MalakiteBlenderTest PRODUCT_NAME "MalakiteBlenderTest")
    target_sources(MalakiteBlenderTest PRIVATE
        Tests/SmokeTest.cpp
        Source/SampleData.cpp
        Source/FusionVoice.cpp
        Source/PluginProcessor.cpp
        Source/MalakiteLookAndFeel.cpp
        Source/SlotPanel.cpp
        Source/PluginEditor.cpp)
    target_compile_definitions(MalakiteBlenderTest PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_FLAC=1
        JUCE_USE_OGGVORBIS=1 JUCE_USE_MP3AUDIOFORMAT=1
        MALAKITE_TEST_BUILD=1)
    target_link_libraries(MalakiteBlenderTest PRIVATE
        MalakiteBlenderAssets
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_recommended_config_flags)
endif()
