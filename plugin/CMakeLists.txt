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

# PRO TOOLS (AAX): built when Avid's AAX SDK is here. The SDK comes with a free Avid developer account
# (developer.avid.com) and may not be shared, so it is never part of this project: point AAX_SDK_PATH at the unzipped
# SDK (the folder that holds Interfaces/AAX.h), or unzip it into ThirdParty/aax-sdk. See PRO-TOOLS.md.
set(AAX_SDK_PATH "$ENV{AAX_SDK_PATH}" CACHE PATH "Avid AAX SDK folder")
if(NOT AAX_SDK_PATH AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/aax-sdk/Interfaces/AAX.h)
    set(AAX_SDK_PATH ${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/aax-sdk)
endif()
if(AAX_SDK_PATH AND EXISTS ${AAX_SDK_PATH}/Interfaces/AAX.h)
    juce_set_aax_sdk_path(${AAX_SDK_PATH})
    list(APPEND FORMATS AAX)
    set(KNOKKIN_AAX ON)
    message(STATUS "KNOKKIN: building the Pro Tools (AAX) plug-in with the SDK at ${AAX_SDK_PATH}")
else()
    message(STATUS "KNOKKIN: no AAX SDK found, so no Pro Tools plug-in (see PRO-TOOLS.md)")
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
    AAX_IDENTIFIER audio.eightfold.knokkin
    AAX_CATEGORY AAX_ePlugInCategory_SWGenerators
    COPY_PLUGIN_AFTER_BUILD FALSE
    FORMATS ${FORMATS})

file(GLOB KNOKKIN_THEME_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Resources/stage/*.jpg ${CMAKE_CURRENT_SOURCE_DIR}/Resources/stage/*.png)
juce_add_binary_data(KnokkinData SOURCES Resources/stage.jpg Resources/basic-pitch.onnx Resources/stage/themes.txt Resources/stage/bodies.txt Resources/originals.zip ${KNOKKIN_THEME_FILES})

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

set(KNOKKIN_SOURCES Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Loopback.cpp Source/Background.cpp)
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

# Pro Tools: the neural engine inside the .aaxplugin, then (with PACE's signing tool and your PACE account) the signature
# Pro Tools asks for. Without a signature the plug-in only opens in Pro Tools Developer.
if(KNOKKIN_AAX)
    if(ORT_LIB)
        if(APPLE)
            add_custom_command(TARGET KNOKKIN_AAX POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_CONTENT_DIR:KNOKKIN_AAX>/Frameworks"
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${ORT_LIB}" "$<TARGET_BUNDLE_CONTENT_DIR:KNOKKIN_AAX>/Frameworks/libonnxruntime.dylib"
                COMMAND codesign --force -s - "$<TARGET_BUNDLE_CONTENT_DIR:KNOKKIN_AAX>/Frameworks/libonnxruntime.dylib")
        else()
            add_custom_command(TARGET KNOKKIN_AAX POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${ORT_LIB}" "$<TARGET_FILE_DIR:KNOKKIN_AAX>/onnxruntime.dll")
        endif()
    endif()
    set(PACE_ACCOUNT "$ENV{PACE_ACCOUNT}" CACHE STRING "PACE (iLok) developer account")
    set(PACE_WCGUID "$ENV{PACE_WCGUID}" CACHE STRING "PACE wrap configuration GUID for KNOKKIN")
    set(PACE_SIGN_ID "$ENV{PACE_SIGN_ID}" CACHE STRING "Windows: code-signing certificate; Mac: Developer ID Application")
    find_program(PACE_WRAPTOOL wraptool PATHS "C:/Program Files (x86)/PACEAntiPiracy/Eden/Fusion/Versions/5/bin" "C:/Program Files/PACE Anti-Piracy/Eden/Fusion/Versions/5/bin" "/Applications/PACEAntiPiracy/Eden/Fusion/Versions/5/bin")
    if(PACE_WRAPTOOL AND PACE_ACCOUNT AND PACE_WCGUID)
        if(APPLE)
            set(AAX_BUNDLE "$<TARGET_BUNDLE_DIR:KNOKKIN_AAX>")
        else()
            set(AAX_BUNDLE "$<TARGET_FILE_DIR:KNOKKIN_AAX>/../..")   # KNOKKIN.aaxplugin/Contents/x64/ -> KNOKKIN.aaxplugin
        endif()
        set(SIGN_ARGS --verbose --account ${PACE_ACCOUNT} --wcguid ${PACE_WCGUID} --allowsigningservice --dsigharden)
        if(APPLE)
            list(APPEND SIGN_ARGS --signid "${PACE_SIGN_ID}")
        else()
            list(APPEND SIGN_ARGS --keyfile "${PACE_SIGN_ID}")
        endif()
        add_custom_command(TARGET KNOKKIN_AAX POST_BUILD
            COMMAND "${PACE_WRAPTOOL}" sign ${SIGN_ARGS} --in "${AAX_BUNDLE}" --out "${AAX_BUNDLE}"
            COMMENT "Signing KNOKKIN.aaxplugin for Pro Tools with PACE")
        message(STATUS "KNOKKIN: the AAX plug-in will be signed with PACE")
    else()
        message(STATUS "KNOKKIN: the AAX plug-in will NOT be signed (needs PACE wraptool, PACE_ACCOUNT and PACE_WCGUID): it opens only in Pro Tools Developer")
    endif()
endif()
