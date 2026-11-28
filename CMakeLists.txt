cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build architectures")

project(Digits VERSION 1.5.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.17-security
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(Digits
    COMPANY_NAME "Extent of the Jam"
    BUNDLE_ID com.extentofthejam.Digits
    PLUGIN_MANUFACTURER_CODE EotJ
    PLUGIN_CODE LGPd
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Synth
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "Digits")

set(DIGITS_PRESETS_ZIP "${CMAKE_CURRENT_BINARY_DIR}/presets/Presets.zip")
file(GLOB_RECURSE DIGITS_PRESET_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/patches/*.fxp")
add_custom_command(
    OUTPUT "${DIGITS_PRESETS_ZIP}"
    COMMAND ${CMAKE_COMMAND} -E rm -rf "${CMAKE_CURRENT_BINARY_DIR}/presets"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/patches" "${CMAKE_CURRENT_BINARY_DIR}/presets/Presets"
    COMMAND ${CMAKE_COMMAND} -E chdir "${CMAKE_CURRENT_BINARY_DIR}/presets" ${CMAKE_COMMAND} -E tar cf Presets.zip --format=zip Presets
    DEPENDS ${DIGITS_PRESET_FILES}
    VERBATIM)

juce_add_binary_data(DigitsBinaryData SOURCES
    graphics/digits/CosNoiseRockerV.png
    graphics/digits/CosSinRockerV.png
    graphics/digits/DialHandle_LCD.png
    graphics/digits/Dial_LCD.png
    graphics/digits/DigitsBG.png
    graphics/digits/HSliderBG.png
    graphics/digits/HSliderNub.png
    graphics/digits/Logo.png
    "${DIGITS_PRESETS_ZIP}")

target_sources(Digits PRIVATE
    src/components/BufferManager.cpp
    src/components/Chorus.cpp
    src/components/Contour.cpp
    src/components/PatchBankListMac.cpp
    src/components/SndBuf.cpp
    src/components/Tables.cpp
    src/components/Voice.cpp
    src/digits/EditorWindow.cpp
    src/digits/PhaseDist.cpp
    src/digits/ResoGen.cpp
    src/digits/VstCore.cpp
    src/juce/PluginEditor.cpp
    src/juce/PluginProcessor.cpp
    src/juce/vstgui-shim/shim_controls_bitmap.cpp
    src/juce/vstgui-shim/shim_controls_text.cpp
    src/juce/vstgui-shim/shim_core.cpp)

target_include_directories(Digits PRIVATE
    src/components
    src/digits
    src/juce
    src/juce/vstgui-shim)

target_compile_definitions(Digits PRIVATE
    DIGITS_JUCE=1
    DIGITS_PRO=1
    FAUX_VST_HEADER=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_compile_options(Digits PRIVATE -Wno-c++11-narrowing)

target_link_libraries(Digits
    PRIVATE
        DigitsBinaryData
        juce::juce_audio_utils
        "-framework Accelerate"
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)

# Offline snapshot/render helper. Reuses the plugin's shared code target, so it
# takes that target's JUCE include paths and module definitions.
add_executable(DigitsTool tools/DigitsTool.cpp)
target_include_directories(DigitsTool PRIVATE $<TARGET_PROPERTY:Digits,INCLUDE_DIRECTORIES>)
target_compile_definitions(DigitsTool PRIVATE $<TARGET_PROPERTY:Digits,COMPILE_DEFINITIONS>)
target_compile_options(DigitsTool PRIVATE -Wno-c++11-narrowing)
target_link_libraries(DigitsTool PRIVATE Digits)
