cmake_minimum_required(VERSION 3.22)

project(INKRUSH VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE
)

FetchContent_MakeAvailable(JUCE)

juce_add_plugin(INKRUSH
    COMPANY_NAME "Birchez"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Inkr
    PLUGIN_CODE Ikrh
    FORMATS VST3 Standalone
    PRODUCT_NAME "INKRUSH"
)

juce_generate_juce_header(INKRUSH)

juce_add_binary_data(INKRUSH_Assets
    SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/public/assets/LOGOINKRUSH.png"
        "${CMAKE_CURRENT_SOURCE_DIR}/public/assets/borde-perilla.png"
        "${CMAKE_CURRENT_SOURCE_DIR}/public/assets/city.png"
        "${CMAKE_CURRENT_SOURCE_DIR}/public/assets/fase-1.png"
        "${CMAKE_CURRENT_SOURCE_DIR}/public/assets/fase-2.png"
        "${CMAKE_CURRENT_SOURCE_DIR}/public/assets/fase-3.png"
        "${CMAKE_CURRENT_SOURCE_DIR}/public/assets/fase-4.png"
        "${CMAKE_CURRENT_SOURCE_DIR}/public/assets/fondo-white.png"
        "${CMAKE_CURRENT_SOURCE_DIR}/public/assets/perilla.png"
)

target_sources(INKRUSH
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
)

target_compile_definitions(INKRUSH
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(INKRUSH
    PRIVATE
        INKRUSH_Assets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
