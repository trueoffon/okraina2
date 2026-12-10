cmake_minimum_required(VERSION 3.15)
project(OkrainaHaasV7 VERSION 7.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 7.0.12
)
FetchContent_MakeAvailable(JUCE)

juce_add_binary_data(PluginAssets SOURCES
    bg.png
)

juce_add_plugin(OkrainaHaasV7
    COMPANY_NAME "OkrainaAudio"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Okrn
    PLUGIN_CODE OkH7
    FORMATS VST3
    PRODUCT_NAME "okraina"
)

target_sources(OkrainaHaasV7 PRIVATE
    PluginProcessor.cpp
    PluginEditor.cpp
)

target_compile_definitions(OkrainaHaasV7 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(OkrainaHaasV7 PRIVATE
    PluginAssets
    juce::juce_audio_utils
    juce::juce_dsp
)
