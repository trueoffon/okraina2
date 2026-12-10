cmake_minimum_required(VERSION 3.22)

project(OkrainaHaasV7 VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(OkrainaHaasV7
    COMPANY_NAME "Okraina"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Okrn
    PLUGIN_CODE Okh7
    FORMATS VST3
    PRODUCT_NAME "OkrainaHaasV7"
)

juce_generate_juce_header(OkrainaHaasV7)

target_sources(OkrainaHaasV7
    PRIVATE
        PluginProcessor.cpp
        PluginProcessor.h
        PluginEditor.cpp
        PluginEditor.h
)

set(BINARY_ASSETS "${CMAKE_CURRENT_SOURCE_DIR}/bg.png")
file(GLOB EXTRA_ASSETS CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/*.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.jpg"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.ttf"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.otf"
)
list(APPEND BINARY_ASSETS ${EXTRA_ASSETS})
list(REMOVE_DUPLICATES BINARY_ASSETS)

juce_add_binary_data(PluginAssets SOURCES ${BINARY_ASSETS})

target_compile_definitions(OkrainaHaasV7
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(OkrainaHaasV7
    PRIVATE
        PluginAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
