cmake_minimum_required(VERSION 3.22)

# Mac: funciona desde macOS Catalina (10.15), en Intel y Apple Silicon.
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Version minima de macOS")
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "Intel + Apple Silicon")
endif()

project(NEOMIX VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.7
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

if(APPLE)
    set(NEOMIX_FORMATS VST3 AU)
else()
    set(NEOMIX_FORMATS VST3)
endif()

juce_add_plugin(NeoMix
    COMPANY_NAME "NeoAncestral"
    BUNDLE_ID "com.neoancestral.neomix"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Neoa
    PLUGIN_CODE Nmx1
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Dynamics EQ
    FORMATS ${NEOMIX_FORMATS}
    PRODUCT_NAME "NeoMix")

target_sources(NeoMix PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(NeoMix PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(NeoMix
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Prueba automatica (solo para desarrollo): cmake -DNEOMIX_TESTS=ON
option(NEOMIX_TESTS "Compilar pruebas" OFF)
if(NEOMIX_TESTS)
    juce_add_console_app(NeoMixTest PRODUCT_NAME "NeoMixTest")
    target_sources(NeoMixTest PRIVATE Tests/Test.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_compile_definitions(NeoMixTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1)
    target_link_libraries(NeoMixTest PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
