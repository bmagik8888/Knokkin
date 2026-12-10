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
juce_add_binary_data(KnokkinData SOURCES Resources/stage.jpg Resources/basic-pitch.onnx Resources/themes/themes.txt ${KNOKKIN_THEME_FILES})

# NEURAL NOTE runs Spotify's Basic Pitch network in ONNX Runtime (MIT). Only its C header is compiled in; the library
# itself is downloaded here and copied next to the plug-in, and the plug-in loads it when Neural Note is first used.
set(ORT_VER 1.20.1)
if(WIN32)
    set(ORT_PKG onnxruntime-win-x64-${ORT_VER}.zip)
elseif(APPLE)
    set(ORT_PKG onnxruntime-osx-universal2-${ORT_VER}.tgz)
endif()
set(ORT_DIR ${CMAKE_BINARY_DIR}/onnxruntime)
if(ORT_PKG AND NOT EXISTS ${ORT_DIR}/${ORT_PKG})
    file(DOWNLOAD https://github.com/microsoft/onnxruntime/releases/download/v${ORT_VER}/${ORT_PKG} ${ORT_DIR}/${ORT_PKG} SHOW_PROGRESS STATUS ORT_STATUS)
    file(ARCHIVE_EXTRACT INPUT ${ORT_DIR}/${ORT_PKG} DESTINATION ${ORT_DIR})
endif()
if(WIN32)
    file(GLOB_RECURSE ORT_LIB ${ORT_DIR}/*/lib/onnxruntime.dll)
elseif(APPLE)
    file(GLOB_RECURSE ORT_LIB ${ORT_DIR}/*/lib/libonnxruntime.${ORT_VER}.dylib)
endif()

set(KNOKKIN_SOURCES Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_sources(KNOKKIN PRIVATE ${KNOKKIN_SOURCES})
target_compile_definitions(KNOKKIN PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_include_directories(KNOKKIN PRIVATE ThirdParty/onnxruntime/include)
target_link_libraries(KNOKKIN PRIVATE KnokkinData juce::juce_audio_utils juce::juce_gui_extra
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# a test without a DAW: plays a written line, records it, checks the MIDI out and takes a picture of the screen
juce_add_console_app(KnokkinTest PRODUCT_NAME "KnokkinTest")
target_sources(KnokkinTest PRIVATE Source/TestMain.cpp ${KNOKKIN_SOURCES})
target_include_directories(KnokkinTest PRIVATE ThirdParty/onnxruntime/include)
target_compile_definitions(KnokkinTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0 KNOKKIN_TEST=1 JUCE_PLUGINHOST_VST3=1)
target_link_libraries(KnokkinTest PRIVATE KnokkinData juce::juce_audio_utils juce::juce_gui_extra juce::juce_recommended_config_flags)

# the neural engine beside each built plug-in (Windows: next to the binary; Mac: Contents/Frameworks)
if(ORT_LIB)
    list(GET ORT_LIB 0 ORT_LIB)
    foreach(t KNOKKIN_VST3 KNOKKIN_Standalone KnokkinTest)
        if(APPLE AND NOT t STREQUAL "KnokkinTest")
            add_custom_command(TARGET ${t} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_CONTENT_DIR:${t}>/Frameworks"
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${ORT_LIB}" "$<TARGET_BUNDLE_CONTENT_DIR:${t}>/Frameworks/libonnxruntime.dylib"
                COMMAND codesign --force -s - "$<TARGET_BUNDLE_CONTENT_DIR:${t}>/Frameworks/libonnxruntime.dylib")
        elseif(APPLE)
            add_custom_command(TARGET ${t} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${t}>/../Frameworks"
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${ORT_LIB}" "$<TARGET_FILE_DIR:${t}>/../Frameworks/libonnxruntime.dylib"
                COMMAND codesign --force -s - "$<TARGET_FILE_DIR:${t}>/../Frameworks/libonnxruntime.dylib")
        else()
            add_custom_command(TARGET ${t} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${ORT_LIB}" "$<TARGET_FILE_DIR:${t}>/onnxruntime.dll")
        endif()
    endforeach()
    if(APPLE)
        add_custom_command(TARGET KNOKKIN_AU POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_CONTENT_DIR:KNOKKIN_AU>/Frameworks"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${ORT_LIB}" "$<TARGET_BUNDLE_CONTENT_DIR:KNOKKIN_AU>/Frameworks/libonnxruntime.dylib"
            COMMAND codesign --force -s - "$<TARGET_BUNDLE_CONTENT_DIR:KNOKKIN_AU>/Frameworks/libonnxruntime.dylib")
    endif()
endif()
