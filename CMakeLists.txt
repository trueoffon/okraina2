cmake_minimum_required(VERSION 3.22)

project(OkrainaHaasV7 VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Подключаем JUCE (поправь путь, если папка с JUCE называется иначе)
add_subdirectory(JUCE)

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

# Генерирует JuceHeader.h — убирает ошибку C1083
juce_generate_juce_header(OkrainaHaasV7)

# Исходники плагина (убери или добавь файлы, если у тебя есть другие .cpp/.h)
target_sources(OkrainaHaasV7
    PRIVATE
        PluginProcessor.cpp
        PluginProcessor.h
        PluginEditor.cpp
        PluginEditor.h
)

# Ассеты (если в проекте есть папка с картинками/шрифтами для BinaryData)
# Если ассетов нет — закомментируй блок juce_add_binary_data и убери PluginAssets из target_link_libraries
file(GLOB_RECURSE ASSET_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Assets/*")
if(ASSET_FILES)
    juce_add_binary_data(PluginAssets SOURCES ${ASSET_FILES})
endif()

target_compile_definitions(OkrainaHaasV7
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(OkrainaHaasV7
    PRIVATE
        $<$<BOOL:${ASSET_FILES}>:PluginAssets>
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
