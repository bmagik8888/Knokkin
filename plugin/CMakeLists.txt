cmake_minimum_required(VERSION 3.22)

project(Knokkin VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Oldest macOS the plugin loads on" FORCE)

# JUCE lives beside this file in external/JUCE and is not part of the repo.
add_subdirectory(external/JUCE)

# A VST3 works in every Windows DAW. AU is the macOS format, so it is added only when building on a Mac.
set(KNOKKIN_FORMATS VST3 Standalone)
if (APPLE)
    list(APPEND KNOKKIN_FORMATS AU)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
endif()

juce_add_plugin(Knokkin
    COMPANY_NAME "EightFold Audio"
    BUNDLE_ID "com.eightfoldaudio.knokkin"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Efau
    PLUGIN_CODE Knkk
    PRODUCT_NAME "Knokkin"
    FORMATS ${KNOKKIN_FORMATS})

target_sources(Knokkin PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(Knokkin PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1)

target_link_libraries(Knokkin PRIVATE
    juce::juce_audio_utils
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# An offline check of the voice: builds a small console program, no DAW needed.
juce_add_console_app(KnokkinSmoke PRODUCT_NAME "KnokkinSmoke")

target_sources(KnokkinSmoke PRIVATE
    Tests/SmokeTest.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(KnokkinSmoke PRIVATE Source)

target_compile_definitions(KnokkinSmoke PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1)

target_link_libraries(KnokkinSmoke PRIVATE
    juce::juce_audio_utils
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
