cmake_minimum_required(VERSION 3.22)
project(KNOKKIN VERSION 1.0.0)

# KNOKKIN' as a plug-in for every DAW: VST3 (Windows and Mac), AU (Mac: Logic, GarageBand) and a standalone app.
# Windows: build.cmd. Mac: build-mac.sh (needs Xcode). See README.md.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "" FORCE)
endif()
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

add_subdirectory(JUCE)

set(FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND FORMATS AU)
endif()

juce_add_plugin(KNOKKIN
    COMPANY_NAME "EightFold Audio"
    COMPANY_WEBSITE "https://eightfold.audio"
    BUNDLE_ID "audio.eightfold.knokkin"
    PLUGIN_MANUFACTURER_CODE Efau
    PLUGIN_CODE Knk8
    PRODUCT_NAME "KNOKKIN"
    DESCRIPTION "808 bass engine with a line writer"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD FALSE
    FORMATS ${FORMATS})

file(GLOB KNOKKIN_THEME_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Resources/themes/*.jpg)
juce_add_binary_data(KnokkinData SOURCES Resources/stage.jpg Resources/themes/themes.txt ${KNOKKIN_THEME_FILES})

set(KNOKKIN_SOURCES Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_sources(KNOKKIN PRIVATE ${KNOKKIN_SOURCES})
target_compile_definitions(KNOKKIN PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(KNOKKIN PRIVATE KnokkinData juce::juce_audio_utils juce::juce_gui_extra
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# a test without a DAW: plays a written line, records it, checks the MIDI out and takes a picture of the screen
juce_add_console_app(KnokkinTest PRODUCT_NAME "KnokkinTest")
target_sources(KnokkinTest PRIVATE Source/TestMain.cpp ${KNOKKIN_SOURCES})
target_compile_definitions(KnokkinTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0 KNOKKIN_TEST=1 JUCE_PLUGINHOST_VST3=1)
target_link_libraries(KnokkinTest PRIVATE KnokkinData juce::juce_audio_utils juce::juce_gui_extra juce::juce_recommended_config_flags)
